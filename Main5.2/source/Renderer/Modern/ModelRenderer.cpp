//OPENCODE - Item 3: BMD Models VBO/VAO - Instancing + persistent buffers + GPU skinning optimizations
#include "stdafx.h"
#include "ModelRenderer.h"
#include "ZzzBMD.h"
#include "ZzzOpenglUtil.h"
#include "ZzzTexture.h"
#include "Renderer/Modern/ModernRenderBackend.h"
#include "Renderer/Modern/GLResources.h"
#include "Renderer/Modern/ShaderProgram.h"
#include "Renderer/Modern/BufferManager.h"
#include "Renderer/Modern/TextureManager.h"
#include <vector>
#include <map>
#include <tuple>
#include <string>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

ModelRenderer::ModelRenderer()
{
}

ModelRenderer::~ModelRenderer()
{
	Shutdown();
}

bool ModelRenderer::Initialize(ModernRenderBackend* backend)
{
	m_Backend = backend;
	if (!backend)
		return false;

	return true;
}

void ModelRenderer::Shutdown()
{
	for (auto& pair : m_ModelMeshes)
	{
		for (auto& mesh : pair.second)
		{
			mesh.vao.Reset();
			mesh.vbo.Reset();
			mesh.ebo.Reset();
		}
	}
	m_ModelMeshes.clear();

	m_Backend = nullptr;
}

bool ModelRenderer::BuildFromBMD(BMD* bmd)
{
	if (!bmd || !bmd->Meshs || bmd->NumMeshs <= 0)
		return false;

	std::string key = bmd->FileName;
	std::vector<MeshGL> meshes(bmd->NumMeshs);

	for (int i = 0; i < bmd->NumMeshs; ++i)
	{
		if (!BuildMeshGL(bmd, i, meshes[i]))
		{
			return false;
		}
	}

	m_ModelMeshes[key] = std::move(meshes);
	return true;
}

bool ModelRenderer::BuildMeshGL(BMD* bmd, int meshIndex, MeshGL& outMesh)
{
	const Mesh_t& mesh = bmd->Meshs[meshIndex];
	if (!mesh.Vertices || !mesh.Triangles || mesh.NumVertices <= 0 || mesh.NumTriangles <= 0)
		return false;

	std::vector<VertexSkinned> vertices;
	std::vector<unsigned short> indices;
	std::map<std::tuple<int, int, int>, unsigned short> cornerIndices;
	indices.reserve(mesh.NumTriangles * 3);

	for (int t = 0; t < mesh.NumTriangles; ++t)
	{
		const Triangle_t& polygon = mesh.Triangles[t];
		if (polygon.Polygon != 3 && polygon.Polygon != 4)
			return false;

		unsigned short corners[4];
		for (int c = 0; c < polygon.Polygon; ++c)
		{
			const int v = polygon.VertexIndex[c];
			const int n = mesh.Normals ? polygon.NormalIndex[c] : -1;
			const int uv = mesh.TexCoords ? polygon.TexCoordIndex[c] : -1;
			if (v < 0 || v >= mesh.NumVertices ||
				(mesh.Normals && (n < 0 || n >= mesh.NumNormals)) ||
				(mesh.TexCoords && (uv < 0 || uv >= mesh.NumTexCoords)))
				return false;

			const auto key = std::make_tuple(v, n, uv);
			const auto existing = cornerIndices.find(key);
			if (existing != cornerIndices.end())
			{
				corners[c] = existing->second;
				continue;
			}

			if (vertices.size() >= 65536u)
				return false;

			VertexSkinned vertex{};
			const Vertex_t& position = mesh.Vertices[v];
			VectorCopy(position.Position, vertex.position);
			vertex.normal[1] = 1.0f;
			if (n >= 0)
				VectorCopy(mesh.Normals[n].Normal, vertex.normal);
			if (uv >= 0)
			{
				vertex.texCoord[0] = mesh.TexCoords[uv].TexCoordU;
				vertex.texCoord[1] = mesh.TexCoords[uv].TexCoordV;
			}
			vertex.boneWeights[0] = 1.0f;
			vertex.boneIndices[0] = position.Node;
			corners[c] = static_cast<unsigned short>(vertices.size());
			cornerIndices.emplace(key, corners[c]);
			vertices.push_back(vertex);
		}

		indices.insert(indices.end(), corners, corners + 3);
		if (polygon.Polygon == 4)
			indices.insert(indices.end(), { corners[0], corners[2], corners[3] });
	}

	outMesh.indexCount = (int)indices.size();
	outMesh.textureIndex = mesh.Texture;
	outMesh.hasTexture = (mesh.Texture >= 0);

	if (!outMesh.vao.Create()) return false;
	outMesh.vao.Bind();

	if (!outMesh.vbo.Create()) return false;
	outMesh.vbo.Bind();
	outMesh.vbo.Upload((GLsizeiptr)(vertices.size() * sizeof(VertexSkinned)), vertices.data(), GL_STATIC_DRAW);

	if (!outMesh.ebo.Create()) return false;
	outMesh.ebo.Bind();
	outMesh.ebo.Upload((GLsizeiptr)(indices.size() * sizeof(unsigned short)), indices.data(), GL_STATIC_DRAW);

	SetupVertexAttribs(outMesh);

	return true;
}

void ModelRenderer::SetupVertexAttribs(const MeshGL& mesh)
{
	mesh.vao.Bind();
	mesh.vbo.Bind();
	mesh.ebo.Bind();

	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VertexSkinned), (void*)offsetof(VertexSkinned, position));

	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(VertexSkinned), (void*)offsetof(VertexSkinned, normal));

	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(VertexSkinned), (void*)offsetof(VertexSkinned, texCoord));

	glEnableVertexAttribArray(3);
	glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(VertexSkinned), (void*)offsetof(VertexSkinned, boneWeights));

	glEnableVertexAttribArray(4);
	glVertexAttribIPointer(4, 4, GL_INT, sizeof(VertexSkinned), (void*)offsetof(VertexSkinned, boneIndices));

	glBindVertexArray(0);
}

void ModelRenderer::UpdateBoneMatrices(const float* matrices, int count)
{
	if (!m_Backend || count <= 0 || count > MODERN_MAX_BONES)
		return;

	m_Backend->UpdateBoneMatrices(matrices, count);
}

void ModelRenderer::UpdateBoneMatrices(const float (*boneMatrices)[3][4], int boneCount)
{
	if (!m_Backend || boneCount <= 0 || boneCount > MODERN_MAX_BONES)
		return;

	for (int i = 0; i < boneCount; ++i)
	{
		float* mat4 = &m_BoneUploadScratch[i * 16];
		memset(mat4, 0, sizeof(float) * 16);
		mat4[0]  = boneMatrices[i][0][0]; mat4[4]  = boneMatrices[i][0][1]; mat4[8]  = boneMatrices[i][0][2]; mat4[12] = boneMatrices[i][0][3];
		mat4[1]  = boneMatrices[i][1][0]; mat4[5]  = boneMatrices[i][1][1]; mat4[9]  = boneMatrices[i][1][2]; mat4[13] = boneMatrices[i][1][3];
		mat4[2]  = boneMatrices[i][2][0]; mat4[6]  = boneMatrices[i][2][1]; mat4[10] = boneMatrices[i][2][2]; mat4[14] = boneMatrices[i][2][3];
		mat4[3]  = 0.0f;                  mat4[7]  = 0.0f;                  mat4[11] = 0.0f;                  mat4[15] = 1.0f;

	}

	UpdateBoneMatrices(m_BoneUploadScratch.data(), boneCount);
}

void ModelRenderer::RenderMeshGL(const MeshGL& mesh, ShaderProgram* shader, int renderFlags, float alpha, int textureOverride)
{
	if (!shader) return;

	shader->Bind();

	bool useTexture = mesh.hasTexture && (textureOverride == -1);
	int texIndex = (textureOverride != -1) ? textureOverride : mesh.textureIndex;

	shader->SetInt("uHasTexture", useTexture ? 1 : 0);
	shader->SetInt("uDiffuseMap", 0);
	shader->SetFloat("uAlpha", alpha);

	if (useTexture && texIndex >= 0)
	{
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, texIndex);
	}

	mesh.vao.Bind();
	glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_SHORT, 0);
	glBindVertexArray(0);
}

void ModelRenderer::Render(BMD* bmd, int renderFlags, float alpha, int hiddenMesh, int blendMesh, float blendMeshLight, int textureOverride)
{
	if (!m_Backend || !bmd || !bmd->Meshs)
		return;

	std::string key = bmd->FileName;
	auto it = m_ModelMeshes.find(key);
	if (it == m_ModelMeshes.end())
	{
		if (!BuildFromBMD(bmd))
			return;
		it = m_ModelMeshes.find(key);
		if (it == m_ModelMeshes.end())
			return;
	}

	ShaderProgram* shader = m_Backend->GetShader(ModernRenderBackend::SHADER_SKINNED_MESH);
	if (!shader)
		return;

	m_Backend->BindBoneBuffer();

	UpdateBoneMatrices(BoneTransform, bmd->NumBones);

	auto& meshes = it->second;
	for (int i = 0; i < bmd->NumMeshs; ++i)
	{
		if (i == hiddenMesh) continue;
		if (i >= (int)meshes.size()) continue;

		MeshGL& meshGL = meshes[i];
		if (meshGL.indexCount <= 0) continue;

		RenderMeshGL(meshGL, shader, renderFlags, alpha, textureOverride);
	}
}

ModelRenderer g_ModelRenderer;
