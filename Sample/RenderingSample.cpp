#include "GameMath.h"
#include "Rendering.h"
#include <iostream>
#include <SDL2/SDL.h>
#include <string>

const int WINDOW_WIDTH = 800;
const int WINDOW_HEIGHT = 600;

const std::string SAMPLE_MODEL_FLOOR    = "./RenderingSample/SampleFloorModel.json";
const std::string SAMPLE_MODEL_WALL     = "./RenderingSample/SampleWallModel.json";
const std::string SAMPLE_MODEL_SKIN     = "./RenderingSample/SampleSkinModel.json";
const std::string SAMPLE_MODEL_OUTLINE  = "./RenderingSample/SampleOutlineModel.json";

const std::string SAMPLE_SHADER_VERT        = "./RenderingSample/SampleShader.vert";
const std::string SAMPLE_SHADER_FRAG        = "./RenderingSample/SampleShader.frag";

const std::string SAMPLE_OUTLINE_SHADER_VERT = "./RenderingSample/SampleOutline.vert";
const std::string SAMPLE_OUTLINE_SHADER_FRAG = "./RenderingSample/SampleOutline.frag";

const std::string SAMPLE_POSTPROCESS_VERT   = "./RenderingSample/SamplePostProcess.vert";
const std::string SAMPLE_SEPIA_SHADER_FRAG  = "./RenderingSample/SampleSepia.frag";
const std::string SAMPLE_MANGA_SHADER_FRAG  = "./RenderingSample/SampleManga.frag";
const std::string SAMPLE_UNDER_WATER_SHADER_FRAG = "./RenderingSample/SampleUnderWater.frag";

ResourceID gMeshShaderID;
ResourceID gOutlineShaderID;
ResourceID gSepiaShaderID;
ResourceID gMangaShaderID;
ResourceID gUnderWaterShaderID;

bool gEnableSepia = false;
bool gEnableManga = false;
bool gEnableUnderWater = false;

struct Object
{
    ResourceID mID;
    Vector3 mPos;
    Quaternion mRot;
    float mScale;
};
Object SkinModel;
Object FloorModel;
Object WallModel[3];
Object OutlineModel;

bool Initialize(SDL_Window*& window, Renderer& renderer);
bool LoadModel(Renderer& renderer, const std::string& modelFileName, ResourceID& outMeshID);
bool LoadShader(Renderer& renderer, const std::string& vertFileName, const std::string& fragFileName, ResourceID& outShaderID);
bool SetData(Renderer& renderer);
void ToggleShader(SDL_Event& event);
void Draw(Renderer& renderer, SDL_Window* window);
void DrawModel(Renderer& renderer);
void DrawOutline(Renderer& renderer);
void DrawSepia(Renderer& renderer);
void DrawManga(Renderer& renderer);
void DrawUnderWater(Renderer& renderer);

int main(int argc, char* argv[])
{
    std::cout << "RenderingSample" << std::endl;

    SDL_Window* window = nullptr;
    Renderer renderer;
    if (!Initialize(window, renderer))
    {
        std::cout << "Initialization failed" << std::endl;
        return -1;
    }

    if (!LoadShader(renderer, SAMPLE_SHADER_VERT, SAMPLE_SHADER_FRAG, gMeshShaderID))
    {
        std::cout << "Failed to load shader" << std::endl;
        return -1;
    }

    if (!LoadShader(renderer, SAMPLE_OUTLINE_SHADER_VERT, SAMPLE_OUTLINE_SHADER_FRAG, gOutlineShaderID))
    {
        std::cout << "Failed to load outline shader" << std::endl;
        return -1;
    }

    if (!LoadShader(renderer, SAMPLE_POSTPROCESS_VERT, SAMPLE_SEPIA_SHADER_FRAG, gSepiaShaderID))
    {
        std::cout << "Failed to load sepia shader" << std::endl;
        return -1;
    }

    if (!LoadShader(renderer, SAMPLE_POSTPROCESS_VERT, SAMPLE_MANGA_SHADER_FRAG, gMangaShaderID))
    {
        std::cout << "Failed to load manga shader" << std::endl;
        return -1;
    }

    if (!LoadShader(renderer, SAMPLE_POSTPROCESS_VERT, SAMPLE_UNDER_WATER_SHADER_FRAG, gUnderWaterShaderID))
    {
        std::cout << "Failed to load under water shader" << std::endl;
        return -1;
    }

    if (!SetData(renderer))
    {
        std::cout << "Failed to SetData" << std::endl;
        return -1;
    }

    bool running = true;
    while (running)
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (event.type == SDL_QUIT)
            {
                running = false;
            }
            else
            {
                ToggleShader(event);
            }
        }

        // 描画処理
        Draw(renderer, window);
    }

    return 0;
}

bool Initialize(SDL_Window*& window, Renderer& renderer)
{
    // SDL2の初期化
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO) != 0)
    {
        std::cout << "Failed to initialize SDL2: " << SDL_GetError() << std::endl;
        return false;
    }

    // SDL2のウィンドウ作成
    renderer.SetGraphicsAPI(GraphicsAPI::OpenGL);
    if (!renderer.PrepareWindow())
    {
        std::cout << "Failed to prepare window" << std::endl;
        return false;
    }
    window = SDL_CreateWindow(
        "RenderingSample",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        WINDOW_WIDTH,
        WINDOW_HEIGHT,
        SDL_WINDOW_OPENGL
    );
    if (!window)
    {
        std::cout << "Failed to create window: " << SDL_GetError() << std::endl;
        return false;
    }

    // レンダラーの初期化
    if (!renderer.Initialize(window, WINDOW_WIDTH, WINDOW_HEIGHT))
    {
        std::cout << "Failed to initialize renderer" << std::endl;
        return false;
    }

    return true;
}

bool LoadModel(Renderer& renderer, const std::string& modelFileName, ResourceID& outMeshID)
{
    // モデルのロード処理
    if (!renderer.GetMesh(modelFileName, outMeshID))
    {
        std::cout << "Failed to load model: " << modelFileName << std::endl;
        return false;
    }
    return true;
}

bool LoadShader(Renderer& renderer, const std::string& vertFileName, const std::string& fragFileName, ResourceID& outShaderID)
{
    // シェーダーのロード処理
    if (!renderer.GetShader(vertFileName, fragFileName, outShaderID))
    {
        std::cout << "Failed to load shader: " << vertFileName << ", " << fragFileName << std::endl;
        return false;
    }
    return true;
}

bool SetData(Renderer& renderer)
{
    // SkinModel
    {
        if (!LoadModel(renderer, SAMPLE_MODEL_SKIN, SkinModel.mID))
        {
            std::cout << "Failed to load model" << std::endl;
            return false;
        }

        SkinModel.mPos = Vector3(0.0f, -0.5f, 1.5f);

        // モデル座標系 (up=+Z, front=+X) → レンダラー座標系 (up=+Y, front=-Z) の変換
        // up(+Z) → up(+X)
        Quaternion qFront(Vector3::UnitY, -Math::PiOver2);
        // up(+X) → up(+Y)
        Quaternion qUp(Vector3::UnitZ, -Math::PiOver2);
        // Yを軸に反転
        Quaternion qY180(Vector3::UnitY, Math::Pi);

        Quaternion qTmp = Quaternion::Concatenate(qFront, qUp);
        SkinModel.mRot = Quaternion::Concatenate(qTmp, qY180);

        SkinModel.mScale = 1.0f;
    }

    // FloorModel
    {
        if (!LoadModel(renderer, SAMPLE_MODEL_FLOOR, FloorModel.mID))
        {
            std::cout << "Failed to load model" << std::endl;
            return false;
        }

        FloorModel.mPos = Vector3(0.0f, -0.75f, 3.0f);

        FloorModel.mRot = Quaternion(Vector3::UnitX, Math::PiOver2);

        FloorModel.mScale = 1.0f;
    }

    // WallModel
    {
        for (auto& wall : WallModel)
        {
            if (!LoadModel(renderer, SAMPLE_MODEL_WALL, wall.mID))
            {
                std::cout << "Failed to load model" << std::endl;
                return false;
            }

            wall.mScale = 1.0f;
        }

        WallModel[0].mPos = Vector3(0.0f, 1.5f, 5.5f);
        WallModel[0].mRot = Quaternion(Vector3::UnitZ, Math::PiOver2);

        WallModel[1].mPos = Vector3(2.0f, 1.5f, 3.0f);
        WallModel[1].mRot = Quaternion(Vector3::UnitY, Math::PiOver2);

        WallModel[2].mPos = Vector3(-2.0f, 1.5f, 3.0f);
        WallModel[2].mRot = Quaternion(Vector3::UnitY, -Math::PiOver2);
    }

    // OutlineModel
    {
        if (!LoadModel(renderer, SAMPLE_MODEL_OUTLINE, OutlineModel.mID))
        {
            std::cout << "Failed to load model" << std::endl;
            return false;
        }

        OutlineModel.mPos = Vector3(0.5f, 0.3f, 2.0f);

        OutlineModel.mRot = Quaternion(Vector3::UnitZ, Math::PiOver2);

        OutlineModel.mScale = 0.2f;
    }

    return true;
}

void ToggleShader(SDL_Event& event)
{
    if (event.type == SDL_KEYDOWN && event.key.repeat == 0)
    {
        if (event.key.keysym.sym == SDLK_F1)
        {
            gEnableSepia = !gEnableSepia;
            std::cout << "Sepia: " << (gEnableSepia ? "ON" : "OFF") << std::endl;
        }
        else if (event.key.keysym.sym == SDLK_F2)
        {
            gEnableManga = !gEnableManga;
            std::cout << "Manga: " << (gEnableManga ? "ON" : "OFF") << std::endl;
        }
        else if (event.key.keysym.sym == SDLK_F3)
        {
            gEnableUnderWater = !gEnableUnderWater;
            std::cout << "UnderWater: " << (gEnableUnderWater ? "ON" : "OFF") << std::endl;
        }
    }
}

void Draw(Renderer& renderer, SDL_Window* window)
{
    Vector3 cameraPosition(0.0f, 0.0f, 0.0f);
    Vector3 cameraTarget(0.0f, 0.0f, 1.0f);
    Vector3 cameraUp(0.0f, 1.0f, 0.0f);
    Matrix4 viewMatrix = Matrix4::CreateLookAt(cameraPosition, cameraTarget, cameraUp);
    float fov = Math::ToRadians(45.0f); // ラジアンに変換
    float nearPlane = 0.1f;
    float farPlane = 100.0f;
    Matrix4 projectionMatrix = Matrix4::CreatePerspectiveFOV(
        fov, 
        static_cast<float>(WINDOW_WIDTH), 
        static_cast<float>(WINDOW_HEIGHT), 
        nearPlane, 
        farPlane);

    DrawModel(renderer);
    DrawOutline(renderer);
    if (gEnableSepia)
    {
        DrawSepia(renderer);
    }
    if (gEnableManga)
    {
        DrawManga(renderer);
    }
    if (gEnableUnderWater)
    {
        DrawUnderWater(renderer);
    }

    renderer.DrawScene(viewMatrix, projectionMatrix);

    renderer.Draw(window);
}

void DrawModel(Renderer& renderer)
{
    // Skin
    Renderer::MeshDrawInfo meshDrawInfo;
    meshDrawInfo.MeshID = SkinModel.mID;
    meshDrawInfo.TextureIdx = 0;
    Matrix4 rotMatrix = Matrix4::CreateFromQuaternion(SkinModel.mRot);
    Matrix4 worldMatrix;
    worldMatrix = Matrix4::CreateScale(SkinModel.mScale);
    worldMatrix *= rotMatrix;
    worldMatrix *= Matrix4::CreateTranslation(SkinModel.mPos);
    meshDrawInfo.WorldTransform = worldMatrix;
    meshDrawInfo.ShaderID = gMeshShaderID;
    meshDrawInfo.ShaderParams = {
        Renderer::ShaderParameter("uWorldTransform", worldMatrix),
    };
    renderer.DrawMesh(meshDrawInfo);

    // Floor
    meshDrawInfo.MeshID = FloorModel.mID;
    meshDrawInfo.ShaderID = gMeshShaderID;
    rotMatrix = Matrix4::CreateFromQuaternion(FloorModel.mRot);
    worldMatrix = Matrix4::CreateScale(FloorModel.mScale);
    worldMatrix *= rotMatrix;
    worldMatrix *= Matrix4::CreateTranslation(FloorModel.mPos);
    meshDrawInfo.ShaderParams = {
        Renderer::ShaderParameter("uWorldTransform", worldMatrix),
    };
    renderer.DrawMesh(meshDrawInfo);

    // Wall
    for (const auto& wall : WallModel)
    {
        meshDrawInfo.MeshID = wall.mID;
        meshDrawInfo.ShaderID = gMeshShaderID;
        worldMatrix = Matrix4::CreateScale(wall.mScale);
        worldMatrix *= Matrix4::CreateFromQuaternion(wall.mRot);
        worldMatrix *= Matrix4::CreateTranslation(wall.mPos);
        meshDrawInfo.ShaderParams = {
            Renderer::ShaderParameter("uWorldTransform", worldMatrix),
        };
        renderer.DrawMesh(meshDrawInfo);
    }
}

void DrawOutline(Renderer& renderer)
{
    // Outline
    Renderer::MeshDrawInfo meshDrawInfo;
    meshDrawInfo.MeshID = OutlineModel.mID;
    meshDrawInfo.TextureIdx = 0;
    meshDrawInfo.RenderState.CullMode = Renderer::CullMode::Front; // カリングを反転させる
    Matrix4 rotMatrix = Matrix4::CreateFromQuaternion(OutlineModel.mRot);
    Matrix4 worldMatrix;
    worldMatrix = Matrix4::CreateScale(OutlineModel.mScale);
    worldMatrix *= rotMatrix;
    worldMatrix *= Matrix4::CreateTranslation(OutlineModel.mPos);
    meshDrawInfo.WorldTransform = worldMatrix;
    meshDrawInfo.ShaderID = gOutlineShaderID;
    meshDrawInfo.ShaderParams = {
        Renderer::ShaderParameter("uWorldTransform", worldMatrix),
        Renderer::ShaderParameter("uOutlineWidth", 0.02f),
        Renderer::ShaderParameter("uResolution", Vector2(static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT))),
        Renderer::ShaderParameter("uView", renderer.GetViewMatrix()),
        Renderer::ShaderParameter("uProjection", renderer.GetProjMatrix()),
    };
    renderer.DrawMesh(meshDrawInfo);

    meshDrawInfo.RenderState.CullMode = Renderer::CullMode::Back; // カリングを元に戻す
    meshDrawInfo.ShaderID = gMeshShaderID;
    renderer.DrawMesh(meshDrawInfo);
}

void DrawSepia(Renderer& renderer)
{
    // Sepia PostProcess
    Renderer::PostProcessDrawInfo postProcessInfo;
    postProcessInfo.ShaderID = gSepiaShaderID;
    postProcessInfo.ShaderParams = {
        Renderer::ShaderParameter("uTexture", 0),
    };
    renderer.DrawPostProcess(postProcessInfo);
}

void DrawManga(Renderer& renderer)
{
    // Manga PostProcess
    Renderer::PostProcessDrawInfo postProcessInfo;
    postProcessInfo.ShaderID = gMangaShaderID;
    postProcessInfo.ShaderParams = {
        Renderer::ShaderParameter("uTexture", 0),
        Renderer::ShaderParameter("uResolution", Vector2(static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT))),
    };
    renderer.DrawPostProcess(postProcessInfo);
}

void DrawUnderWater(Renderer& renderer)
{
    // UnderWater PostProcess
    Renderer::PostProcessDrawInfo postProcessInfo;
    postProcessInfo.ShaderID = gUnderWaterShaderID;
    postProcessInfo.ShaderParams = {
        Renderer::ShaderParameter("uTexture", 0),
        Renderer::ShaderParameter("uResolution", Vector2(static_cast<float>(WINDOW_WIDTH), static_cast<float>(WINDOW_HEIGHT))),
        Renderer::ShaderParameter("uTime", static_cast<float>(SDL_GetTicks()) / 1000.0f), // 時間を秒単位で渡す
    };
    renderer.DrawPostProcess(postProcessInfo);
}