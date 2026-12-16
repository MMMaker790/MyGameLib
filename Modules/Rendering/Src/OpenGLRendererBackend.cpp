#include "OpenGLRendererBackend.h"
#include "LoaderModel.h"
#include <GL/glew.h>
#include <type_traits>


namespace
{
// 埋め込みシェーダーソース（外部ファイル依存を排除）
const char* kGBufferResolveVert = R"glsl(#version 330

// 頂点属性（PosNormTexレイアウト: loc0=位置vec3, loc2=テクスチャ座標vec2）
layout(location = 0) in vec3 inPosition;
layout(location = 2) in vec2 inTexCoord;

out vec2 fragTexCoord;

void main()
{
    // スクリーンクアッドをフルスクリーンに展開（位置は±0.5なので×2）
    gl_Position = vec4(inPosition.xy * 2.0, 0.0, 1.0);

    // テクスチャ座標
    fragTexCoord = inTexCoord;
}
)glsl";

const char* kGBufferResolveFrag = R"glsl(#version 330

// vertから
in vec2 fragTexCoord;

// uniform
uniform sampler2D uTexDiffuse;    // テクスチャユニット0
uniform sampler2D uTexNormal;     // テクスチャユニット1
uniform sampler2D uTexWorldPos;   // テクスチャユニット2
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uAmbientLight;

out vec4 fragColor;

void main()
{
    // Gバッファから読み出し
    vec4 diffuse = texture(uTexDiffuse, fragTexCoord);
    vec3 normal  = normalize(texture(uTexNormal, fragTexCoord).rgb);
    vec3 worldPos = texture(uTexWorldPos, fragTexCoord).xyz;

    // 遅延ライティング（平行光源＋環境光）
    float diff = max(dot(normal, normalize(uLightDir)), 0.0);
    vec3 lighting = uAmbientLight + uLightColor * diff;

    fragColor = vec4(diffuse.rgb * lighting, diffuse.a);
}
)glsl";

const char* kSampleShaderVert = R"glsl(#version 330

// 頂点属性
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inTexCoord;

// uniform
uniform mat4 uWorldTransform;
uniform mat4 uViewProj;

out vec2 fragTexCoord;
out vec3 fragNormal;
out vec3 fragWorldPos;

void main()
{
    // 座標変換
    // ワールド座標
    vec4 pos = vec4(inPosition, 1.0);
    pos = pos * uWorldTransform;
    fragWorldPos = pos.xyz;

    // クリップ座標
    gl_Position = pos * uViewProj;

    // 法線変換
    fragNormal = (vec4(inNormal, 0.0f) * uWorldTransform).xyz;

    // テクスチャ座標
    fragTexCoord = inTexCoord;
}
)glsl";

const char* kGBufferFrag = R"glsl(#version 330

// vertから
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec3 fragWorldPos;

// uniform
uniform sampler2D uTexture;

// Gバッファへの出力
layout(location = 0) out vec4 outDiffuse;   // 拡散色＋アルファ
layout(location = 1) out vec4 outNormal;    // 法線
layout(location = 2) out vec4 outWorldPos;  // ワールド座標

void main()
{
    vec4 texColor = texture(uTexture, fragTexCoord);

    // 拡散色（アルファチャンネルもそのまま）
    outDiffuse = texColor;

    // 法線（正規化して符号付きのまま格納）
    outNormal = vec4(normalize(fragNormal), 1.0);

    // ワールド座標
    outWorldPos = vec4(fragWorldPos, 1.0);
}
)glsl";
}

// OpenGLのステートを元に戻すRAIIガード
// 各Draw関数の先頭で宣言することで、早期returnやcontinue時でも確実に元の状態に戻せる
struct GLStateGuard
{
    GLint       boundFramebuffer        = 0;
    GLint       boundReadFramebuffer    = 0;
    GLint       boundDrawFramebuffer    = 0;
    GLfloat     clearColor[4]           = { 0.0f, 0.0f, 0.0f, 0.0f };
    GLboolean   depthTest               = GL_FALSE;
    GLboolean   depthMask               = GL_FALSE;
    GLenum      depthFunc               = GL_LESS;
    GLboolean   blend                   = GL_FALSE;
    GLenum      blendSrcRGB             = 0;
    GLenum      blendDstRGB             = 0;
    GLenum      blendSrcAlpha           = 0;
    GLenum      blendDstAlpha           = 0;
    GLboolean   cullFace                = GL_FALSE;
    GLenum      cullFaceMode            = GL_BACK;
    GLenum      activeTexture           = GL_TEXTURE0;
    GLint       textureBinding2D        = 0;
    GLint       vertexArrayBinding      = 0;
    GLint       currentProgram          = 0;

    GLStateGuard() { Save(); }
    ~GLStateGuard() { Restore(); }

    void Save()
    {
        glGetIntegerv   (GL_FRAMEBUFFER_BINDING         , &boundFramebuffer                         );
        glGetIntegerv   (GL_READ_FRAMEBUFFER_BINDING    , &boundReadFramebuffer                     );
        glGetIntegerv   (GL_DRAW_FRAMEBUFFER_BINDING    , &boundDrawFramebuffer                     );
        glGetFloatv     (GL_COLOR_CLEAR_VALUE           , clearColor                                );
        glGetBooleanv   (GL_DEPTH_TEST                  , &depthTest                                );
        glGetBooleanv   (GL_DEPTH_WRITEMASK             , &depthMask                                );
        glGetIntegerv   (GL_DEPTH_FUNC                  , reinterpret_cast<GLint*>(&depthFunc)      );
        glGetBooleanv   (GL_BLEND                       , &blend                                    );
        glGetIntegerv   (GL_BLEND_SRC_RGB               , reinterpret_cast<GLint*>(&blendSrcRGB)    );
        glGetIntegerv   (GL_BLEND_DST_RGB               , reinterpret_cast<GLint*>(&blendDstRGB)    );
        glGetIntegerv   (GL_BLEND_SRC_ALPHA             , reinterpret_cast<GLint*>(&blendSrcAlpha)  );
        glGetIntegerv   (GL_BLEND_DST_ALPHA             , reinterpret_cast<GLint*>(&blendDstAlpha)  );
        glGetBooleanv   (GL_CULL_FACE                   , &cullFace                                 );
        glGetIntegerv   (GL_CULL_FACE_MODE              , reinterpret_cast<GLint*>(&cullFaceMode)   );
        glGetIntegerv   (GL_ACTIVE_TEXTURE              , reinterpret_cast<GLint*>(&activeTexture)  );
        glGetIntegerv   (GL_TEXTURE_BINDING_2D          , &textureBinding2D                         );
        glGetIntegerv   (GL_VERTEX_ARRAY_BINDING        , &vertexArrayBinding                       );
        glGetIntegerv   (GL_CURRENT_PROGRAM             , &currentProgram                           );
    }

    void Restore()
    {
        glBindFramebuffer(GL_FRAMEBUFFER        , static_cast<GLuint>(boundFramebuffer)     );
        glBindFramebuffer(GL_READ_FRAMEBUFFER   , static_cast<GLuint>(boundReadFramebuffer) );
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER   , static_cast<GLuint>(boundDrawFramebuffer) );
        glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
        if (depthTest == GL_TRUE)
        {
            glEnable(GL_DEPTH_TEST);
        }
        else
        {
            glDisable(GL_DEPTH_TEST);
        }
        glDepthMask(depthMask);
        glDepthFunc(depthFunc);
        if (blend == GL_TRUE)
        {
            glEnable(GL_BLEND);
        }
        else
        {
            glDisable(GL_BLEND);
        }
        glBlendFuncSeparate(blendSrcRGB, blendDstRGB, blendSrcAlpha, blendDstAlpha);
        if (cullFace == GL_TRUE)
        {
            glEnable(GL_CULL_FACE);
        }
        else
        {
            glDisable(GL_CULL_FACE);
        }
        glCullFace(cullFaceMode);
        glActiveTexture(activeTexture);
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(textureBinding2D));
        glBindVertexArray(static_cast<GLuint>(vertexArrayBinding));
        glUseProgram(static_cast<GLuint>(currentProgram));
    }
};

// NOTE: 仮
#include <iostream>

OpenGLRendererBackend::~OpenGLRendererBackend()
{
}

bool OpenGLRendererBackend::PrepareWindow()
{
    // OpenGLの属性の設定
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);

    SDL_GL_SetAttribute(SDL_GL_RED_SIZE,	8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,	8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,	8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE,	8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,	24);

    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);
    
    return true;
}

bool OpenGLRendererBackend::Initialize(void *windowHandle, float screenWidth, float screenHeight)
{
    SDL_Window *window = static_cast<SDL_Window*>(windowHandle);

    // コンテキスト取得
    mGLContext = SDL_GL_CreateContext(window);
    if (!mGLContext)
    {
        return false;
    }

    // コンテキストをカレントにする
    if (SDL_GL_MakeCurrent(window, mGLContext) != 0)
    {
        return false;
    }

    // GLEWの初期化
    glewExperimental = GL_TRUE;
    if(glewInit() != GLEW_OK)
    {
        return false;
    }

    // いくつかのプラットフォームではGLEWの初期化後にOpenGLのエラーが発生することがある
    // これをクリアしておく
    glGetError();

    // Gバッファの初期化
    int width = static_cast<int>(screenWidth);
    int height = static_cast<int>(screenHeight);
    if(!mGBuffer.Create(width, height))
    {
        return false;
    }

    // ポストプロセス用バッファの初期化
    if (!mPostProcessBuffer.Create(width, height))
    {
        return false;
    }

    // スクリーンクアッドの頂点配列を作成（Gバッファ合成パスで使用）
    if (!CreateScreenQuadVertexArray())
    {
        return false;
    }

    // 遅延シェーディング用合成シェーダーをロード（埋め込みシェーダーを使用）
    if (!GetEmbeddedShader("GBufferResolve", kGBufferResolveVert, kGBufferResolveFrag, mGBufferResolveShader))
    {
        return false;
    }

    glBindVertexArray(0);

    mScreenWidth = screenWidth;
    mScreenHeight = screenHeight;

    return true;
}

void OpenGLRendererBackend::Shutdown()
{
    // Gバッファの破棄
    mGBuffer.Destroy();

    // コンテキストの破棄
    SDL_GL_DeleteContext(mGLContext);
}

bool OpenGLRendererBackend::GetTexture(const std::string &fileName, ResourceID &outID)
{
    // キャッシュに存在するか
    for (const auto &pair : mTextures)
    {
        if (pair.second.GetFileName() == fileName)
        {
            outID = pair.first;
            return true;
        }
    }

    // キャッシュに存在しない場合は新規ロード
    Texture texture;
    if (!texture.Load(fileName))
    {
        return false;
    }

    // キャッシュに追加
    outID = mNextResourceID++;
    mTextures.emplace(outID, std::move(texture));

    return true;
}

bool OpenGLRendererBackend::GetMesh(const std::string &fileName, ResourceID &outID)
{
    // キャッシュに存在するか
    for (const auto &pair : mMeshes)
    {
        if (pair.second.GetFileName() == fileName)
        {
            outID = pair.first;
            return true;
        }
    }

    // キャッシュに存在しない場合は新規ロード
    // NOTE: MeshのロードにRendererが要る
    Mesh mesh;
    if (!LoaderModel::LoadMesh(fileName, mesh, GetRenderer()))
    {
        return false;
    }

    // キャッシュに追加
    outID = mNextResourceID++;
    mMeshes.try_emplace(outID, std::move(mesh));

    return true;
}

bool OpenGLRendererBackend::GetSkeleton(const std::string &fileName, ResourceID &outID)
{
    // キャッシュに存在するか
    for (const auto &pair : mSkeletons)
    {
        if (pair.second.GetFileName() == fileName)
        {
            outID = pair.first;
            return true;
        }
    }

    // キャッシュに存在しない場合は新規ロード
    Skeleton skeleton;
    if (!LoaderModel::LoadSkeleton(fileName, skeleton))
    {
        return false;
    }

    // キャッシュに追加
    outID = mNextResourceID++;
    mSkeletons.emplace(outID, std::move(skeleton));

    return true;
}

bool OpenGLRendererBackend::GetShader(const std::string &vertexShaderFileName, const std::string &fragmentShaderFileName, ResourceID &outID)
{
    // キャッシュに存在するか
    for (const auto &pair : mShaders)
    {
        if (pair.second.GetVertexShaderFileName() == vertexShaderFileName &&
            pair.second.GetFragmentShaderFileName() == fragmentShaderFileName)
        {
            outID = pair.first;
            return true;
        }
    }

    // キャッシュに存在しない場合は新規ロード
    Shader shader;
    if (!shader.Load(vertexShaderFileName, fragmentShaderFileName))
    {
        return false;
    }

    // キャッシュに追加
    outID = mNextResourceID++;
    mShaders.emplace(outID, std::move(shader));

    return true;
}


bool OpenGLRendererBackend::GetEmbeddedShader(const std::string &logicalName,
                                              const std::string &vertSource,
                                              const std::string &fragSource,
                                              ResourceID &outID)
{
    // キャッシュに存在するか
    for (const auto &pair : mShaders)
    {
        if (pair.second.GetVertexShaderFileName() == logicalName + ".vert")
        {
            outID = pair.first;
            return true;
        }
    }

    // キャッシュに存在しない場合は新規ロード
    Shader shader;
    if (!shader.LoadFromSource(logicalName + ".vert", logicalName + ".frag", vertSource, fragSource))
    {
        return false;
    }

    // キャッシュに追加
    outID = mNextResourceID++;
    mShaders.emplace(outID, std::move(shader));

    return true;
}

void OpenGLRendererBackend::ReleaseTexture(ResourceID textureID)
{
    mTextures.erase(textureID);
}

void OpenGLRendererBackend::ReleaseMesh(ResourceID meshID)
{
    mMeshes.erase(meshID);
}

void OpenGLRendererBackend::ReleaseSkeleton(ResourceID skeletonID)
{
    mSkeletons.erase(skeletonID);
}

void OpenGLRendererBackend::ReleaseShader(ResourceID shaderID)
{
    mShaders.erase(shaderID);
}

void OpenGLRendererBackend::ReleaseAllResources()
{
    mTextures   .clear();
    mMeshes     .clear();
    mSkeletons  .clear();
    mShaders    .clear();
}

void OpenGLRendererBackend::DrawFrame(const FrameDrawInfo &drawInfo)
{
    // OpenGLステートを関数終了時に元に戻す
    GLStateGuard guard;

    // バックバッファのクリア
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    for (const auto &sceneDrawInfo : drawInfo.DrawInfoList)
    {
        DrawMesh(sceneDrawInfo.View, sceneDrawInfo.Projection, sceneDrawInfo.MeshDrawInfos);

        // 合成パス：Gバッファの内容をポストプロセス用バッファに書き出す（遅延ライティング）
        glBindFramebuffer(GL_FRAMEBUFFER, mPostProcessBuffer.GetWriteBufferID());

        // 合成シェーダー
        auto resolveShaderIter = mShaders.find(mGBufferResolveShader);
        if (resolveShaderIter != mShaders.end())
        {
            Shader &resolveShader = resolveShaderIter->second;
            resolveShader.SetActive();

            // Gバッファテクスチャをバインド（SetTexturesActive でユニット0/1/2に設定）
            mGBuffer.SetTexturesActive();
            resolveShader.SetIntUniform("uTexDiffuse", 0);
            resolveShader.SetIntUniform("uTexNormal", 1);
            resolveShader.SetIntUniform("uTexWorldPos", 2);

            // NOTE: 仮ライティングパラメータ
            resolveShader.SetVector3Uniform("uLightDir", Vector3(0.5f, -1.0f, -0.5f));
            resolveShader.SetVector3Uniform("uLightColor", Vector3(1.0f, 1.0f, 1.0f));
            resolveShader.SetVector3Uniform("uAmbientLight", Vector3(0.3f, 0.3f, 0.3f));

            // スクリーンクアッドを描画
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);
            mScreenQuadVertexArray.SetActive();
            glDrawElements(GL_TRIANGLES, mScreenQuadVertexArray.GetNumIndices(), GL_UNSIGNED_INT, nullptr);
            mPostProcessBuffer.Swap();
        }

        // DrawLighting(
        //     sceneDrawInfo.View,
        //     sceneDrawInfo.Projection,
        //     sceneDrawInfo.PointLightDrawInfos,
        //     sceneDrawInfo.SpotLightDrawInfos,
        //     sceneDrawInfo.DirectionalLightDrawInfos,
        //     sceneDrawInfo.AmbientLightDrawInfos
        // );
        //DrawTransparent(sceneDrawInfo);
        //DrawEffects(sceneDrawInfo);
        //Draw3DSprites(sceneDrawInfo);
        //Draw2DSprites(sceneDrawInfo);
        DrawPostProcess(sceneDrawInfo.PostProcessDrawInfos);

        // 最終結果をデフォルトフレームバッファに転送
        GLint viewport[4] = {};
        glGetIntegerv(GL_VIEWPORT, viewport);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, mPostProcessBuffer.GetReadBufferID());
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(
            0, 0, viewport[2], viewport[3],
            0, 0, viewport[2], viewport[3],
            GL_COLOR_BUFFER_BIT, GL_NEAREST
        );
        //DrawUI(sceneDrawInfo);
        

    }

    // バッファのスワップ
    SDL_GL_SwapWindow(static_cast<SDL_Window*>(drawInfo.WindowHandle));
}

void OpenGLRendererBackend::DrawMesh(
    const Matrix4 &view, 
    const Matrix4 &proj, 
    const std::vector<Renderer::MeshDrawInfo> &drawInfo)
{
    // OpenGLステートを関数終了時に元に戻す
    GLStateGuard guard;

    // ジオメトリパス：Gバッファに描画
    glBindFramebuffer(GL_FRAMEBUFFER, mGBuffer.GetBufferID());

    // Gバッファの全色アタッチメントに描画
    std::vector<GLenum> drawBuffers = {
        GL_COLOR_ATTACHMENT0,
        GL_COLOR_ATTACHMENT1,
        GL_COLOR_ATTACHMENT2
    };
    glDrawBuffers(static_cast<GLsizei>(drawBuffers.size()), drawBuffers.data());

    // バッファのクリア
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glCullFace(GL_BACK);
    glDepthFunc(GL_LESS);

    for (const auto &meshDrawInfo : drawInfo)
    {
        // 描画処理

        GLStateGuard meshGuard; // メッシュごとにステートを元に戻す

        if(meshDrawInfo.RenderState.CullMode == Renderer::CullMode::None)
        {
            glDisable(GL_CULL_FACE);
        }
        else
        {
            glEnable(GL_CULL_FACE);
            if(meshDrawInfo.RenderState.CullMode == Renderer::CullMode::Front)
            {
                glCullFace(GL_FRONT);
            }
            else
            {
                glCullFace(GL_BACK);
            }
        }

        if(meshDrawInfo.RenderState.DepthTest)
        {
            glEnable(GL_DEPTH_TEST);
        }
        else
        {
            glDisable(GL_DEPTH_TEST);
        }
        
        if(meshDrawInfo.RenderState.DepthWrite)
        {
            glDepthMask(GL_TRUE);
        }
        else
        {
            glDepthMask(GL_FALSE);
        }

        // 埋め込みシェーダーを使用してGバッファ用シェーダを取得
        ResourceID gBufferShaderID;
        if (!GetEmbeddedShader("GBuffer", kSampleShaderVert, kGBufferFrag, gBufferShaderID))
        {
            continue;
        }
        auto gBufferShaderIter = mShaders.find(gBufferShaderID);
        if (gBufferShaderIter == mShaders.end())
        {
            continue;
        }
        Shader &shader = gBufferShaderIter->second;
        shader.SetActive();

        // シェーダーパラメータの設定
        SetShaderParameters(shader, meshDrawInfo.ShaderParams);
        shader.SetMatrixUniform("uViewProj", view * proj);

        // 頂点配列
        auto meshIter = mMeshes.find(meshDrawInfo.MeshID);
        if (meshIter == mMeshes.end())
        {
            continue;
        }
        Mesh &mesh = meshIter->second;
        VertexArray *vertexArray = mesh.GetVertexArray();
        vertexArray->SetActive();

        // テクスチャ
        auto texture = mesh.GetTexture(meshDrawInfo.TextureIdx);
        if (texture)
        {
            auto textureIter = mTextures.find(texture);
            if (textureIter != mTextures.end())
            {
                textureIter->second.SetActive(0);
            }
        }

        // 描画
        glDrawElements(GL_TRIANGLES, vertexArray->GetNumIndices(), GL_UNSIGNED_INT, nullptr);
    }
}

void OpenGLRendererBackend::DrawLighting(
    const Matrix4 &view,
    const Matrix4 &proj,
    const std::vector<Renderer::PointLightDrawInfo> &pointLightInfo,
    const std::vector<Renderer::SpotLightDrawInfo> &spotLightInfo,
    const std::vector<Renderer::DirectionalLightDrawInfo> &directionalLightInfo,
    const std::vector<Renderer::AmbientLightDrawInfo> &ambientLightInfo
)
{
    // OpenGLステートを関数終了時に元に戻す
    GLStateGuard guard;

    glBindFramebuffer(GL_FRAMEBUFFER, mPostProcessBuffer.GetWriteBufferID());

    mGBuffer.SetTexturesActive();

    // バッファのクリア
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    glDisable(GL_DEPTH_TEST);

    // シェーダー
    auto shaderIter = mShaders.find(mLightShader);
    if (shaderIter == mShaders.end())
    {
        return;
    }
    Shader &shader = shaderIter->second;
    shader.SetActive();

    // カメラ位置をシェーダーに渡す
    Matrix4 invView = view;
    invView.Invert();
    shader.SetVector3Uniform("uCameraPos", invView.GetTranslation());

    // 環境光
    // HACK: AmbientLightDrawInfosは複数の環境光を想定しているが、現状は1つしか描画しない
    if (!ambientLightInfo.empty())
    {
        const auto &ambientLight = ambientLightInfo[0];
        shader.SetVector3Uniform("uAmbientLight", ambientLight.Color);
    }

    // 平行光源
    // HACK: DirectionalLightDrawInfosは複数の平行光源を想定しているが、現状は1つしか描画しない
    if (!directionalLightInfo.empty())
    {
        const auto &dirLight = directionalLightInfo[0];
        shader.SetVector3Uniform("uDirLight.Direction", dirLight.Direction);
        shader.SetVector3Uniform("uDirLight.DiffuseColor", dirLight.DiffuseColor);
        shader.SetVector3Uniform("uDirLight.SpecularColor", dirLight.SpecularColor);
    }

    // 描画
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);

    // 深度バッファをコピー
    glBindFramebuffer(GL_READ_FRAMEBUFFER, mGBuffer.GetBufferID());
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, mPostProcessBuffer.GetWriteBufferID());
    int width = static_cast<int>(mScreenWidth);
    int height = static_cast<int>(mScreenHeight);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);

    // 点光源の描画
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_GEQUAL);

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);

    // ライトのメッシュ内にカメラが入ったときに正しく描画されるように表面をカリングする
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);

    // シェーダー
    shaderIter = mShaders.find(mLightShader);
    if (shaderIter == mShaders.end())
    {
        return;
    }
    shader = shaderIter->second;
    shader.SetActive();
    shader.SetMatrixUniform("uViewProj", view * proj);

    // 頂点配列
    auto meshIter = mMeshes.find(mSphereMesh);
    if (meshIter == mMeshes.end())
    {
        return;
    }
    Mesh &mesh = meshIter->second;
    VertexArray *vertexArray = mesh.GetVertexArray();
    vertexArray->SetActive();

    mGBuffer.SetTexturesActive();

    for (const auto &pointLightDrawInfo : pointLightInfo)
    {
        // 点光源の位置と半径をシェーダーに渡す
        shader.SetMatrixUniform("uPointLight.WorldTransform", pointLightDrawInfo.WorldTransform);
        shader.SetVector3Uniform("uPointLight.Position", pointLightDrawInfo.Position);
        shader.SetFloatUniform("uPointLight.Radius", pointLightDrawInfo.Radius);
        shader.SetVector3Uniform("uPointLight.Color", pointLightDrawInfo.Color);
        shader.SetFloatUniform("uPointLight.Intensity", pointLightDrawInfo.Intensity);

        // 描画
        glDrawElements(GL_TRIANGLES, vertexArray->GetNumIndices(), GL_UNSIGNED_INT, nullptr);
    }

    mPostProcessBuffer.Swap();
}

void OpenGLRendererBackend::DrawPostProcess(const std::vector<Renderer::PostProcessDrawInfo> &postProcessInfo)
{
    // OpenGLステートを関数終了時に元に戻す
    GLStateGuard guard;

    glDisable(GL_DEPTH_TEST);
    mScreenQuadVertexArray.SetActive();

    for (const auto &postProcessInfo : postProcessInfo)
    {
        // ポストプロセスの描画処理

        // 出力先を書き込みバッファに指定
        glBindFramebuffer(GL_FRAMEBUFFER, mPostProcessBuffer.GetWriteBufferID());

        // 前の段階の結果を読み込みテクスチャとしてバインド
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, mPostProcessBuffer.GetReadTextureID());

        // シェーダー
        auto shaderIter = mShaders.find(postProcessInfo.ShaderID);
        if (shaderIter == mShaders.end())
        {
            continue;
        }

        Shader &shader = shaderIter->second;
        shader.SetActive();

        // シェーダーパラメータの設定
        SetShaderParameters(shader, postProcessInfo.ShaderParams);

        // 描画
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);

        // バッファのスワップ
        mPostProcessBuffer.Swap();
    }
}

void OpenGLRendererBackend::SetShaderParameters(Shader &shader, const std::vector<Renderer::ShaderParameter> &params)
{
    for (const auto &param : params)
    {
        std::visit(
            [&shader, &param](const auto &value)
            {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, int>)
                {
                    shader.SetIntUniform(param.Name.c_str(), value);
                }
                else if constexpr (std::is_same_v<T, float>)
                {
                    shader.SetFloatUniform(param.Name.c_str(), value);
                }
                else if constexpr (std::is_same_v<T, Vector2>)
                {
                    shader.SetVector2Uniform(param.Name.c_str(), value);
                }
                else if constexpr (std::is_same_v<T, Vector3>)
                {
                    shader.SetVector3Uniform(param.Name.c_str(), value);
                }
                else if constexpr (std::is_same_v<T, Matrix4>)
                {
                    shader.SetMatrixUniform(param.Name.c_str(), value);
                }
            },
            param.Value
        );
    }
}

bool OpenGLRendererBackend::CreateScreenQuadVertexArray()
{
    float vertices[] = {
        // 位置(x, y, z)    法線(x, y, z)    テクスチャ(u, v)
        -0.5f, -0.5f, 0.0f,  0.0f, 0.0f, 1.0f,  0.0f, 0.0f,
         0.5f, -0.5f, 0.0f,  0.0f, 0.0f, 1.0f,  1.0f, 0.0f,
         0.5f,  0.5f, 0.0f,  0.0f, 0.0f, 1.0f,  1.0f, 1.0f,
        -0.5f,  0.5f, 0.0f,  0.0f, 0.0f, 1.0f,  0.0f, 1.0f
    };

    unsigned int indices[] = {
        0, 1, 2,
        2, 3, 0
    };

    mScreenQuadVertexArray = VertexArray(vertices, 4, VertexArray::Layout::PosNormTex, indices, 6);

    return true;
}