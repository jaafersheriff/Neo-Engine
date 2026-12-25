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

using namespace neo;

/* Game object definitions */

namespace GPUDriven {

	namespace {
		constexpr int kGridSize = 10; // Objects per axis, so 1,000 total
		constexpr float kGridSpacing = 3.f;

		// Same order as the ranges from Demo::_initSharedGeometry
		constexpr const char* kMeshNames[] = { "cube", "sphere", "icosahedron" };
	}

	IDemo::Config Demo::getConfig() const {
		IDemo::Config config;
		config.name = "GPU Driven";
		return config;
	}

	void Demo::init(ECS& ecs, ResourceManagers& resourceManagers) {
		const std::array<MeshRange, kNumMeshes> meshRanges = _initSharedGeometry(resourceManagers);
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
		mCommands.clear();
		mNumPrimitives = 0;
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
					mCommands.push_back(DrawCommand{
						meshRanges[meshIndex].mIndexCount,
						1, // instance count
						meshRanges[meshIndex].mFirstIndex,
						static_cast<int32_t>(meshRanges[meshIndex].mBaseVertex),
						static_cast<uint32_t>(mObjects.size() - 1) // index in mObjects, which is being written to in this loop
					});
					mNumPrimitives += meshRanges[meshIndex].mIndexCount / 3;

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
		if (params.mGPUDriven) {
			_drawObjects(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity);
		}
		else {
			drawPhong<OpaqueComponent>(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity);
		}
	}

	void Demo::imGuiEditor(ECS& ecs, ResourceManagers& resourceManagers) {
		NEO_UNUSED(resourceManagers);
		if (auto paramsView = ecs.getComponent<GPUDrivenParamsComponent>()) {
			ImGui::Checkbox("GPU driven", &std::get<1>(*paramsView).mGPUDriven);
		}
		ImGui::Text("Objects: %d", static_cast<int>(mObjects.size()));
		ImGui::Text("Commands: %d", static_cast<int>(mCommands.size()));
	}

	std::array<MeshRange, Demo::kNumMeshes> Demo::_initSharedGeometry(const ResourceManagers& resourceManagers) {
		// The same generators and arguments as Engine::_createPrefabs
		const std::unique_ptr<MeshLoadDetails> meshes[kNumMeshes] = {
			// Need to call these directly to extract the raw vert data
			prefabs::generateCube(),
			prefabs::generateSphere(2),
			prefabs::generateIcosahedron(),
		};

		std::array<MeshRange, kNumMeshes> meshRanges;
		PackedGeometry geometry;
		for (int i = 0; i < kNumMeshes; i++) {
			meshRanges[i] = appendMesh(geometry, *meshes[i]);

			// Clean up raw data
			for (auto&& [type, buffer] : meshes[i]->mVertexBuffers) {
				delete[] buffer.mData;
			}
			delete[] meshes[i]->mElementBuffer->mData;
		}

		if (geometry.mIndices.empty()) {
			NEO_LOG_W("No geometry was packed");
			return meshRanges;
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
		return meshRanges;
	}
}
