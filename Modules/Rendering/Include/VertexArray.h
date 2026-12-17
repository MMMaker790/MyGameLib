// ----------------------------------------------------------------
// From Game Programming in C++ by Sanjay Madhav
// Copyright (C) 2017 Sanjay Madhav. All rights reserved.
//
// Released under the BSD License
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#pragma once
#include <string>

class VertexArray
{
public:
	// 頂点レイアウトの種類
	enum Layout
	{
		PosNormTex,
		PosNormSmoothTex,
		PosNormSkinTex
	};

	VertexArray() = default;
	VertexArray(const void *verts, unsigned int numVerts, Layout layout,
				const unsigned int *indices, unsigned int numIndices);
	~VertexArray();

	// コピーは禁止（OpenGLリソースIDの二重所有を防ぐため）
	VertexArray(const VertexArray&) = delete;
	VertexArray& operator=(const VertexArray&) = delete;

	// ムーブは許可
	VertexArray(VertexArray&& other) noexcept;
	VertexArray& operator=(VertexArray&& other) noexcept;

	void *GetVertexBuffer	() const;
	void *GetIndexBuffer	() const;

	void SetActive();

	unsigned int GetNumIndices	() const { return mNumIndices	; }
	unsigned int GetNumVerts	() const { return mNumVerts		; }
	Layout GetLayout() const { return mLayout; }
	std::string GetLayoutName() const { return mLayout == PosNormTex ? "PosNormTex" : (mLayout == PosNormSmoothTex ? "PosNormSmoothTex" : "PosNormSkinTex"); }
	static unsigned int GetVertexSize(VertexArray::Layout layout);

private:
	// いくつの頂点があるか
	unsigned int mNumVerts;
	// いくつのインデックスがあるか
	unsigned int mNumIndices;
	// OpenGLの頂点バッファのID
	unsigned int mVertexBuffer;
	// OpenGLのインデックスバッファのID
	unsigned int mIndexBuffer;
	// OpenGLの頂点配列オブジェクトのID
	unsigned int mVertexArray;
	// 頂点レイアウト
	Layout mLayout;
};