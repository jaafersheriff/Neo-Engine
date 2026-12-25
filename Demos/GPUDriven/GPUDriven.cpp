#include "GPUDriven.hpp"
#include "GPUDrivenParamsComponent.hpp"
#include "Engine/Engine.hpp"

#include "ECS/ECS.hpp"
#include "ECS/Component/CameraComponent/CameraComponent.hpp"
#include "ECS/Component/CameraComponent/CameraControllerComponent.hpp"
#include "ECS/Component/CameraComponent/MainCameraComponent.hpp"
#include "ECS/Component/EngineComponents/TagComponent.hpp"
#include "ECS/Component/HardwareComponent/ViewportDetailsComponent.hpp"
#include "ECS/Component/LightComponent/LightComponent.hpp"
#include "ECS/Component/RenderingComponent/OpaqueComponent.hpp"
#include "ECS/Component/RenderingComponent/MeshComponent.hpp"
#include "ECS/Component/RenderingComponent/MaterialComponent.hpp"
#include "ECS/Component/RenderingComponent/PhongRenderComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "ECS/Systems/CameraSystems/CameraControllerSystem.hpp"

#include "Renderer/RenderingSystems/PhongRenderer.hpp"
#include "GLBackend/Framebuffer.hpp"
#include "Renderer/RenderingSystems/RenderPass.hpp"

#include "Loader/MeshGenerator.hpp"

#include "Util/HashedString.hpp"

#include <glm/gtc/matrix_transform.hpp>

using namespace neo;

/* Game object definitions */

namespace GPUDriven {

	namespace {
		constexpr int kGridSize = 10; // Objects per axis, so 1,000 total
		constexpr float kGridSpacing = 3.f;

		// Same order as Demo::mMeshRanges
		constexpr const char* kMeshNames[] = { "cube", "sphere", "icosahedron" };
	}

	IDemo::Config Demo::getConfig() const {
		IDemo::Config config;
		config.name = "GPU Driven";
		return config;
	}

	void Demo::init(ECS& ecs, ResourceManagers& resourceManagers) {
		_initSharedGeometry(resourceManagers);
		ecs.submitEntity(std::move(ECS::EntityBuilder{}.attachComponent<GPUDrivenParamsComponent>()));

		/* Camera */
		{
			ecs.submitEntity(std::move(ECS::EntityBuilder{}
				.attachComponent<TagComponent>("Camera")
				.attachComponent<SpatialComponent>(glm::vec3(0.f, 0.f, 55.f), glm::vec3(1.f))
				.attachComponent<CameraComponent>(1.f, 200.f, CameraComponent::Perspective{ 45.f, 1.f })
				.attachComponent<CameraControllerComponent>(0.4f, 7.f)
				.attachComponent<MainCameraComponent>()
			));
		}

		/* Light */
		{
			SpatialComponent spatial(glm::vec3(0.f), glm::vec3(1.f));
			spatial.setLookDir(glm::vec3(-0.7f, -0.6f, -0.32f));
			ecs.submitEntity(std::move(ECS::EntityBuilder{}
				.attachComponent<TagComponent>("Light")
				.attachComponent<SpatialComponent>(spatial)
				.attachComponent<LightComponent>(glm::vec3(1.f), 1.f)
				.attachComponent<MainLightComponent>()
				.attachComponent<DirectionalLightComponent>()
			));
		}

		/* A static grid. Nothing is random, so every run renders the same image */
		// Every object exists twice until 2d: as an ECS entity, and in mObjects
		mObjects.clear();
		mObjectMeshes.clear();
		constexpr float kGridCenter = (kGridSize - 1) / 2.f;
		for (int z = 0; z < kGridSize; z++) {
			for (int y = 0; y < kGridSize; y++) {
				for (int x = 0; x < kGridSize; x++) {
					const glm::vec3 cell(x, y, z);
					const int meshIndex = (x + y + z) % kNumMeshes;

					// CPU draws
					const SpatialComponent spatial((cell - kGridCenter) * kGridSpacing);
					MaterialComponent material;
					material.mAlbedoColor = glm::vec4(0.2f + 0.8f * cell / static_cast<float>(kGridSize - 1), 1.f);

					// GPU driven draws
					mObjects.push_back(ObjectData{
						spatial.getModelMatrix(),
						material.mAlbedoColor
					});
					mObjectMeshes.push_back(static_cast<uint32_t>(meshIndex));

					ecs.submitEntity(std::move(ECS::EntityBuilder{}
						.attachComponent<SpatialComponent>(spatial)
						.attachComponent<MeshComponent>(HashedString(kMeshNames[meshIndex]))
						.attachComponent<PhongRenderComponent>()
						.attachComponent<OpaqueComponent>()
						.attachComponent<MaterialComponent>(material)
					));
				}
			}
		}

		/* Systems - order matters! */
		ecs.addSystem<CameraControllerSystem>();
	}

	void Demo::render(RenderPasses& renderPasses, const ResourceManagers& resourceManagers, const ECS& ecs, const TextureHandle& outputColor, const TextureHandle& outputDepth) {
		const auto [cameraEntity, _, cameraSpatial] = *ecs.getSingleView<MainCameraComponent, SpatialComponent>();

		auto outputTargetHandle = resourceManagers.mFramebufferManager.asyncLoad(
			"Output Target",
			FramebufferExternalAttachments{
				FramebufferAttachment{outputColor},
				FramebufferAttachment{outputDepth},
			},
			resourceManagers.mTextureManager
		);
		renderPasses.clear(outputTargetHandle, types::framebuffer::AttachmentBit::Color | types::framebuffer::AttachmentBit::Depth, glm::vec4(0.f, 0.f, 0.f, 1.f));

		auto viewport = std::get<1>(*ecs.cGetComponent<ViewportDetailsComponent>());

		const auto& params = std::get<1>(*ecs.cGetComponent<GPUDrivenParamsComponent>());
		if (params.mPreviewSharedGeometry) {
			_drawSharedGeometryPreview(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity);
		}
		else if (params.mDrawObjects) {
			_drawObjects(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity);
		}
		else {
			drawPhong<OpaqueComponent>(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity);
		}
	}

	void Demo::imGuiEditor(ECS& ecs, ResourceManagers& resourceManagers) {
		NEO_UNUSED(resourceManagers);
		if (auto paramsView = ecs.getComponent<GPUDrivenParamsComponent>()) {
			ImGui::Checkbox("Preview shared geometry", &std::get<1>(*paramsView).mPreviewSharedGeometry);
			ImGui::Checkbox("Draw from object buffer", &std::get<1>(*paramsView).mDrawObjects);
		}
		ImGui::Text("Objects: %d", static_cast<int>(mObjects.size()));
		for (int i = 0; i < kNumMeshes; i++) {
			const MeshRange& range = mMeshRanges[i];
			ImGui::Text("%s: indices %u, first index %u, base vertex %d", kMeshNames[i], range.mIndexCount, range.mFirstIndex, range.mBaseVertex);
		}
	}

	void Demo::_initSharedGeometry(const ResourceManagers& resourceManagers) {
		// The same generators and arguments as Engine::_createPrefabs
		const std::unique_ptr<MeshLoadDetails> meshes[kNumMeshes] = {
			// Need to call these directly to extract the raw vert data
			prefabs::generateCube(),
			prefabs::generateSphere(2),
			prefabs::generateIcosahedron(),
		};

		PackedGeometry geometry;
		for (int i = 0; i < kNumMeshes; i++) {
			mMeshRanges[i] = appendMesh(geometry, *meshes[i]);

			// Clean up raw data
			for (auto&& [type, buffer] : meshes[i]->mVertexBuffers) {
				delete[] buffer.mData;
			}
			delete[] meshes[i]->mElementBuffer->mData;
		}

		if (geometry.mIndices.empty()) {
			NEO_LOG_W("No geometry was packed");
			return;
		}

		auto floatBuffer = [](const std::vector<float>& data, uint32_t components) {
			return MeshLoadDetails::VertexBuffer{
				components,
				0,
				types::ByteFormats::Float,
				false,
				static_cast<uint32_t>(data.size()),
				0,
				static_cast<uint32_t>(data.size() * sizeof(float)),
				reinterpret_cast<const uint8_t*>(data.data())
			};
		};

		MeshLoadDetails details;
		details.mPrimtive = types::mesh::Primitive::Triangles;
		details.mVertexBuffers[types::mesh::VertexType::Position] = floatBuffer(geometry.mPositions, 3);
		details.mVertexBuffers[types::mesh::VertexType::Normal] = floatBuffer(geometry.mNormals, 3);
		details.mVertexBuffers[types::mesh::VertexType::Texture0] = floatBuffer(geometry.mUVs, 2);
		details.mElementBuffer = {
			static_cast<uint32_t>(geometry.mIndices.size()),
			kPackedIndexFormat,
			static_cast<uint32_t>(geometry.mIndices.size() * sizeof(PackedIndex)),
			reinterpret_cast<const uint8_t*>(geometry.mIndices.data())
		};

		mSharedMesh = resourceManagers.mMeshManager.asyncLoad(HashedString("Shared Geometry"), details);
	}

	// One of each mesh, side by side, all drawn from the shared buffers
	// TODO - this should be in a standalone file
	void Demo::_drawSharedGeometryPreview(RenderPasses& renderPasses, const FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const ECS::Entity cameraEntity) const {
		renderPasses.renderPass(outputTargetHandle, viewport, RenderState{}, [this, cameraEntity](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Shared Geometry Preview");
			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Phong Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Vertex, "model.vert")
				.setStage(types::shader::Stage::Fragment, "phong.frag")
			);
			if (!resourceManagers.mShaderManager.isValid(shaderHandle) || !resourceManagers.mMeshManager.isValid(mSharedMesh)) {
				return;
			}

			ShaderDefines defines;
			MakeDefine(DIRECTIONAL_LIGHT);
			defines.set(DIRECTIONAL_LIGHT);
			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, defines);
			shader.bind();

			const auto& cameraSpatial = ecs.cGetComponent<SpatialComponent>(cameraEntity);
			shader.bindUniform("P", ecs.cGetComponent<CameraComponent>(cameraEntity)->getProj());
			shader.bindUniform("V", cameraSpatial->getView());
			shader.bindUniform("camPos", cameraSpatial->getPosition());

			auto&& [_, __, light, lightSpatial] = *ecs.getSingleView<MainLightComponent, LightComponent, SpatialComponent>();
			shader.bindUniform("lightCol", light.mColor);
			shader.bindUniform("lightDir", -lightSpatial.getLookDir());

			shader.bindUniform("albedo", glm::vec4(0.8f, 0.8f, 0.8f, 1.f));

			// TODO - this should be extracted from a component
			const Mesh& mesh = resourceManagers.mMeshManager.resolve(mSharedMesh);
			for (int i = 0; i < kNumMeshes; i++) {
				// TODO - M should live in a shader buffer
				glm::mat4 M = glm::translate(glm::mat4(1.f), glm::vec3((i - 1) * 1.5f, 0.f, 49.f));
				M = glm::rotate(M, 0.6f, glm::normalize(glm::vec3(1.f, 1.f, 0.f)));
				shader.bindUniform("M", M);
				shader.bindUniform("N", glm::mat3(M));

				// Mesh::draw takes the index offset in bytes
				const MeshRange& range = mMeshRanges[i];
				mesh.draw(range.mIndexCount, range.mFirstIndex * sizeof(PackedIndex), range.mBaseVertex);
			}
		}, "Shared Geometry Preview");
	}

}
