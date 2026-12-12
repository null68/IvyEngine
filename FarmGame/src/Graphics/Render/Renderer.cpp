#include "Renderer.h"
#include "../Shader/ShaderStorage.h"
#include "../Texture/TextureStorage.h"
#include "../Geometry/QuadGeometry.h"
#include "RenderStats.h"
#include <glad/glad.h>
#include <algorithm>

namespace Engine {
	CameraComponent* Renderer::s_ActiveCamera = nullptr;
	std::vector<std::unique_ptr<IRenderBatch>> Renderer::s_Batches;

	std::unordered_map<Renderer::MeshBatchKey, std::vector<MeshBatch*>, Renderer::MeshBatchKeyHasher> Renderer::s_MeshBatchLookup;
	std::unordered_map<Renderer::ParticleBatchKey, std::vector<ParticleBatch*>, Renderer::ParticleBatchKeyHasher> Renderer::s_ParticleBatchLookup;
	std::unordered_map<Renderer::UIBatchKey, std::vector<UIBatch*>, Renderer::UIBatchKeyHasher> Renderer::s_UIBatchLookup;

	int Renderer::s_ViewportWidth = 800;
	int Renderer::s_ViewportHeight = 600;


	void Renderer::Init() {
		glEnable(GL_DEPTH_TEST);

		glDepthFunc(GL_LESS);
		glEnable(GL_CULL_FACE);
		glCullFace(GL_BACK);
		glFrontFace(GL_CCW);

		glClearColor(0.1f, 0.1f, 0.1f, 1.0f);

		try {
			ShaderStorage::GetInstance().Load("BasicShader", "assets/shaders/BasicVertexShader.glsl", "assets/shaders/BasicFragmentShader.glsl");
			ShaderStorage::GetInstance().Load("ParticleShader", "assets/shaders/ParticleVertexShader.glsl", "assets/shaders/ParticleFragmentShader.glsl");
			ShaderStorage::GetInstance().Load("UIShader", "assets/shaders/UIVertexShader.glsl", "assets/shaders/UIFragmentShader.glsl");
		}
		catch (const std::runtime_error& e) {
			std::cerr << "Error loading default shaders in Renderer::Init: " << e.what() << std::endl;
		}

		s_Batches.clear();
		s_MeshBatchLookup.clear();
		s_ParticleBatchLookup.clear();
		s_UIBatchLookup.clear();
		s_ActiveCamera = nullptr;
	}

	void Renderer::Shutdown() {
		s_Batches.clear();
		s_MeshBatchLookup.clear();
		s_ParticleBatchLookup.clear();
		s_UIBatchLookup.clear();

		ShaderStorage::GetInstance().Shutdown();
		TextureStorage::GetInstance().Shutdown();
		QuadGeometry::Shutdown();
	}

	void Renderer::SetViewportSize(int width, int height) {
		s_ViewportWidth = width;
		s_ViewportHeight = height;

		glViewport(0, 0, s_ViewportWidth, s_ViewportHeight);
	}

	void Renderer::BeginScene(CameraComponent& camera) {
		RenderStats::Reset();
		s_ActiveCamera = &camera;
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		for (auto& batch : s_Batches) {
			batch->Begin();
		}
	}

	void Renderer::EndScene() {
		std::stable_sort(s_Batches.begin(), s_Batches.end(), [](const std::unique_ptr<IRenderBatch>& a, const std::unique_ptr<IRenderBatch>& b) {
			if (!a->HasContent()) return false;
			if (!b->HasContent()) return true;
			if (a->GetQueue() != b->GetQueue())
				return static_cast<int>(a->GetQueue()) < static_cast<int>(b->GetQueue());
			return a->GetSortOrder() < b->GetSortOrder();
		});

		glm::mat4 view = s_ActiveCamera->GetViewMatrix();
		glm::mat4 projection = s_ActiveCamera->GetProjectionMatrix();

		glm::mat4 skyboxView = glm::mat4(glm::mat3(view));

		glm::mat4 uiView = glm::mat4(1.0f);
		glm::mat4 uiProjection = glm::ortho(
			0.0f, static_cast<float>(s_ViewportWidth),
			static_cast<float>(s_ViewportHeight), 0.0f,
			-1.0f, 1.0f);

		RenderQueue current = RenderQueue::Opaque;
		ApplyRenderState(current);

		for (auto& batch : s_Batches) {
			if (!batch->HasContent())
				continue;

			RenderQueue queue = batch->GetQueue();
			if (queue != current) {
				ApplyRenderState(queue);
				current = queue;
			}

			batch->End();
			switch (queue) {
			case RenderQueue::Skybox:
				batch->Flush(skyboxView, projection);
				break;
			case RenderQueue::UI:
				batch->Flush(uiView, uiProjection);
				break;
			default:
				batch->Flush(view, projection);
				break;
			}            
			RenderStats::Batches++;
		}

		ApplyRenderState(RenderQueue::Opaque); 
		s_ActiveCamera = nullptr;
	}

	template<typename BatchT, typename KeyT, typename HasherT, typename FactoryFn>
	BatchT* Renderer::GetOrCreateBatch(std::unordered_map<KeyT, std::vector<BatchT*>, HasherT>& lookup, const KeyT& key, FactoryFn&& factory) {
		auto& batches = lookup[key];

		auto it = std::partition_point(batches.begin(), batches.end(),
			[](BatchT* b) { return b->IsFull(); });
		if (it != batches.end()) return *it;

		auto owned = factory();
		BatchT* batch = owned.get();

		s_Batches.push_back(std::move(owned));
		batches.push_back(batch);

		return batch;
	}	

	void Renderer::Submit(const Mesh& mesh, TransformComponent& transform, MaterialComponent& material) {
		auto* shader = material.shader.get();
		MeshBatchKey key{ shader, &mesh, material.texture.get(), material.queue};

		MeshBatch* batch = GetOrCreateBatch(s_MeshBatchLookup, key, [shader]() {
			return std::make_unique<MeshBatch>(shader);
		});

		batch->Submit(mesh, transform, material);
	}

	void Renderer::SubmitParticle(const Particle& particle, ShaderProgram* shader, const Texture* texture, RenderQueue queue) {
		if (!shader)
			return;

		ParticleBatchKey key{ shader, texture, queue };

		ParticleBatch* batch = GetOrCreateBatch(s_ParticleBatchLookup, key, [shader, texture, queue]() {
			return std::make_unique<ParticleBatch>(shader, texture, queue);
		});

		batch->Submit(particle);
	}

	void Renderer::SubmitUI(const UIBatch::InstanceData& instance, ShaderProgram* shader, const Texture* texture, int zOrder) {
		if (!shader)
			return;

		UIBatchKey key{ shader, texture, zOrder };

		UIBatch* batch = GetOrCreateBatch(s_UIBatchLookup, key, [shader, texture, zOrder]() {
			return std::make_unique<UIBatch>(shader, texture, zOrder);
		});

		batch->Submit(instance);
	}

	void Renderer::SubmitText(const UITextComponent& uitext) {
		if (!uitext.Visible || !uitext.font || !uitext.font->m_Texture)
			return;

		const Font& font = *uitext.font;
		const Texture* texture = font.m_Texture.get();
		ShaderProgram* shader = uitext.shader ? uitext.shader.get() : ShaderStorage::GetInstance().Get("UIShader").get();

		const float lineHeight = font.m_PixelSize * uitext.Scale;
		float penX = uitext.Position.x;
		float baseY = uitext.Position.y + font.m_PixelSize * uitext.Scale;

		for (unsigned char c : uitext.Text) {
			if (c == '\n') {
				penX = uitext.Position.x;
				baseY += lineHeight;
				continue;
			}

			const Glyph& g = font.Get(c);

			if (g.m_Width > 0) {
				UIBatch::InstanceData instance{};
				instance.Position = { penX + g.m_BearingX * uitext.Scale, baseY - g.m_BearingY * uitext.Scale };
				instance.Size = { g.m_Width * uitext.Scale, g.m_Height * uitext.Scale };
				instance.Color = uitext.Color;
				instance.Rotation = 0.0f;
				instance.UVRect = { g.m_U0, g.m_V0, g.m_U1, g.m_V1 };

				SubmitUI(instance, shader, texture, uitext.ZOrder);
			}

			penX += g.m_Advance * uitext.Scale;
		}
	}


	void Renderer::ApplyRenderState(RenderQueue queue) {
		switch (queue) {
		case RenderQueue::Opaque: 
			glEnable(GL_DEPTH_TEST);
			glDepthMask(GL_TRUE);
			glDepthFunc(GL_LESS);
			glDisable(GL_BLEND);
			glEnable(GL_CULL_FACE);
			break;
		case RenderQueue::Transparent:
			glEnable(GL_DEPTH_TEST);
			glDepthMask(GL_FALSE);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glEnable(GL_CULL_FACE);
			break;
		case RenderQueue::Particles:
			glEnable(GL_DEPTH_TEST);
			glDepthMask(GL_FALSE);
			glDisable(GL_CULL_FACE);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		case RenderQueue::Skybox:
			glDepthFunc(GL_LEQUAL);
			glDepthMask(GL_FALSE);
			glDisable(GL_BLEND);
			glDisable(GL_CULL_FACE);
			break;
		case RenderQueue::UI:
			glDisable(GL_DEPTH_TEST);
			glDisable(GL_CULL_FACE);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			break;
		}
	}

	MeshBatch* Renderer::CreateStaticBatch(const Mesh& mesh, const MaterialComponent& material, std::vector<glm::mat4> transforms) {
		auto owned = std::make_unique<MeshBatch>(material.shader.get());
		MeshBatch* batch = owned.get();
		batch->SetStatic(mesh, material, std::move(transforms));
		s_Batches.push_back(std::move(owned));
		return batch;
	}
}
