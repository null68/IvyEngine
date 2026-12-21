#include "MeshBatch.h"
#include <glad/glad.h>
#include "RenderStats.h"
namespace Engine {
	MeshBatch::MeshBatch(ShaderProgram* shader)
		: m_Shader(shader) {
	}
	MeshBatch::~MeshBatch() {
		if (m_InstanceVBO) glDeleteBuffers(1, &m_InstanceVBO);
	}
	void MeshBatch::Begin()
	{
		if (m_Static) return;
		m_Transforms.clear();
		m_Mesh = nullptr;
		m_Material = nullptr;
	}
	void MeshBatch::Submit(const Mesh& mesh, const TransformComponent& transform, const MaterialComponent& material) {
		if (!m_Mesh)
			m_Mesh = &mesh;
		if (!m_Material)
			m_Material = &material;
		m_Transforms.push_back(transform.GetModelMatrix());
	}

	void MeshBatch::UploadInstanceBuffer() {
		if (m_InstanceVBO == 0) {
			glGenBuffers(1, &m_InstanceVBO);
		}
		glBindBuffer(GL_ARRAY_BUFFER, m_InstanceVBO);
		glBufferData(GL_ARRAY_BUFFER, m_Transforms.size() * sizeof(glm::mat4), m_Transforms.data(), GL_DYNAMIC_DRAW);
	}

	void MeshBatch::Flush(const glm::mat4& view, const glm::mat4& projection)
	{
		if (!HasContent())
			return;

		m_Shader->Bind();
		m_Shader->SetUniformMat4f("u_View", view);
		m_Shader->SetUniformMat4f("u_Projection", projection);

		m_Shader->SetUniformVec3f(
			"u_LightDirection",
			glm::normalize(glm::vec3(-1.0f, -1.0f, -1.0f))
		);

		m_Shader->SetUniformVec3f(
			"u_LightColor",
			glm::vec3(1.0f, 1.0f, 1.0f)
		);

		m_Material->Bind(*m_Shader);

		m_Mesh->Bind();
		m_Mesh->ConfigureInstanceBuffer(m_InstanceVBO);
		//glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
		glDrawElementsInstanced(
			GL_TRIANGLES,
			m_Mesh->GetIndexCount(),
			GL_UNSIGNED_INT,
			nullptr,
			static_cast<GLsizei>(m_Transforms.size())
		);
		RenderStats::DrawCalls++;
		if(!m_Static) m_Transforms.clear();
	}

	void MeshBatch::End() {
		if (!HasContent())
			return;
		if (m_Static && m_Uploaded) return;

		UploadInstanceBuffer();
		m_Uploaded = true;
	}

	bool MeshBatch::IsFull() const {
		return m_Transforms.size() >= MAX_INSTANCES;
	}

	void MeshBatch::SetTransforms(std::vector<glm::mat4> transforms) {
		m_Transforms = std::move(transforms);
		m_Uploaded = false; 
	}

	void MeshBatch::SetStatic(const Mesh& mesh, const MaterialComponent& material, std::vector<glm::mat4> transforms) {
		m_Static = true;
		m_Mesh = &mesh;
		m_StaticMaterial = material;
		m_Material = &m_StaticMaterial;
		m_Transforms = std::move(transforms);
	}
}
