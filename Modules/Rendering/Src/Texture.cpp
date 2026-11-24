#include "Texture.h"
#include <GL/glew.h>
#include <SDL2/SDL.h>
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

Texture::Texture()
	: mTextureID(0)
	, mWidth	(0)
	, mHeight	(0)
{
	
}

Texture::~Texture()
{
	Unload();
}

// ムーブコンストラクタ
Texture::Texture(Texture&& other) noexcept
    : mTextureID(other.mTextureID)
    , mWidth(other.mWidth)
    , mHeight(other.mHeight)
    , mFileName(std::move(other.mFileName))
{
    // 移動元の ID を 0 にして、デストラクタで削除されないようにする！
    other.mTextureID = 0;
    other.mWidth = 0;
    other.mHeight = 0;
}
// ムーブ代入演算子
Texture& Texture::operator=(Texture&& other) noexcept
{
    if (this != &other)
    {
        Unload(); // 既存のリソースを破棄
        mTextureID = other.mTextureID;
        mWidth = other.mWidth;
        mHeight = other.mHeight;
        mFileName = std::move(other.mFileName);
        // 移動元の ID を 0 にリセット
        other.mTextureID = 0;
        other.mWidth = 0;
        other.mHeight = 0;
    }
    return *this;
}

bool Texture::Load(const std::string& fileName)
{
	mFileName = fileName;
	int channels = 0;
	
	// 画像の読み込み
	unsigned char* image = stbi_load(fileName.c_str(), &mWidth, &mHeight, &channels, 0);
	
	if (image == nullptr)
	{
		return false;
	}
	
	// GLフォーマットの決定
	int format = GL_RGB;
	if (channels == 4)
	{
		format = GL_RGBA;
	}
	
	// テクスチャの生成
	glGenTextures(1, &mTextureID);
	glBindTexture(GL_TEXTURE_2D, mTextureID);
	
	glTexImage2D(GL_TEXTURE_2D, 0, format, mWidth, mHeight, 0, format,
				 GL_UNSIGNED_BYTE, image);
	
	stbi_image_free(image);
	
	// GL mipmapの生成
	glGenerateMipmap(GL_TEXTURE_2D);
	// テクスチャフィルタリングの設定
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR	);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR					);

	// 異方性フィルタリングの設定
	if (GLEW_EXT_texture_filter_anisotropic)
	{
		// 最大値を取得
		GLfloat largest;
		glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &largest);
		// 有効化
		glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, largest);
	}
	
	return true;
}

void Texture::Unload()
{
	// テクスチャの削除
	glDeleteTextures(1, &mTextureID);
}

void Texture::CreateFromSurface(SDL_Surface* surface)
{
	mWidth = surface->w;
	mHeight = surface->h;
	
	// テクスチャの生成
	glGenTextures(1, &mTextureID);
	glBindTexture(GL_TEXTURE_2D, mTextureID);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, mWidth, mHeight, 0, GL_BGRA,
				 GL_UNSIGNED_BYTE, surface->pixels);
	
	// テクスチャフィルタリングの設定
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

void Texture::CreateForRendering(int width, int height, unsigned int format)
{
	mWidth = width;
	mHeight = height;

	// テクスチャの生成
	glGenTextures(1, &mTextureID);
	glBindTexture(GL_TEXTURE_2D, mTextureID);
	// 空のテクスチャを作成
	glTexImage2D(GL_TEXTURE_2D, 0, format, mWidth, mHeight, 0, GL_RGB,
		GL_FLOAT, nullptr);

	// テクスチャフィルタリングの設定
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

void Texture::SetActive(int index)
{
	glActiveTexture(GL_TEXTURE0 + index);
	glBindTexture(GL_TEXTURE_2D, mTextureID);
}
