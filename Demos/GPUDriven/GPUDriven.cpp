#include "GPUDriven.hpp"
#include "BuildCommands.hpp"
#include "CollectObjectUpdatesSystem.hpp"
#include "DrawCommand.hpp"
#include "DrawObjects.hpp"
#include "GPUDrivenParamsComponent.hpp"
#include "GPUSceneComponent.hpp"
#include "MaterialData.hpp"
#include "ObjectData.hpp"
#include "ObjectSlotComponent.hpp"
#include "ObjectUpdate.hpp"
#include "PackedGeometry.hpp"
#include "ScatterObjects.hpp"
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
#include "ECS/Component/SpatialComponent/RotationComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "ECS/Systems/CameraSystems/CameraControllerSystem.hpp"
#include "ECS/Systems/TranslationSystems/RotationSystem.hpp"

#include "Renderer/RenderingSystems/PhongRenderer.hpp"
#include "GLBackend/Framebuffer.hpp"
#include "Renderer/RenderingSystems/RenderPass.hpp"

#include "Loader/MeshGenerator.hpp"

#include "Util/HashedString.hpp"

#include <array>
#include <iterator>
#include <tuple>
#include <utility>
#include <vector>

using namespace neo;

/* Game object definitions */

namespace GPUDriven {

	namespace {
		const glm::ivec3 kGridSize(20, 20, 25); // 10,000 total
		constexpr float kGridSpacing = 3.f;
		constexpr int kColorSteps = 4; // Per axis, so 64 distinct colors

		// Same order as the ranges from _loadSharedMesh
		constexpr const char* kMeshNames[] = { "cube", "sphere", "icosahedron" };
		constexpr int kNumMeshes = static_cast<int>(std::size(kMeshNames));

		void _createEntities(ECS& ecs) {
			const glm::vec3 lastCell(kGridSize - 1);
			for (int z = 0; z < kGridSize.z; z++) {
				for (int y = 0; y < kGridSize.y; y++) {
					for (int x = 0; x < kGridSize.x; x++) {
						const glm::vec3 cell(x, y, z);
						const glm::vec3 position = (cell - lastCell / 2.f) * kGridSpacing;

						// Every entity owns its material, but only a few are distinct
						const glm::vec3 colorStep(glm::ivec3(x, y, z) * kColorSteps / kGridSize);
						MaterialComponent material;
						material.mAlbedoColor = glm::vec4(0.2f + 0.8f * colorStep / static_cast<float>(kColorSteps - 1), 1.f);

						ECS::EntityBuilder builder;
						builder.attachComponent<SpatialComponent>(position)
							.attachComponent<MeshComponent>(HashedString(kMeshNames[(x + y + z) % kNumMeshes]))
							.attachComponent<PhongRenderComponent>()
							.attachComponent<OpaqueComponent>()
							.attachComponent<MaterialComponent>(material)
							.attachComponent<RotationComponent>(glm::vec3(0.f, 1.f, 0.5f));
						ecs.submitEntity(std::move(builder));
					}
				}
			}
		}

		// Packs every mesh into one. Returns it, and a buffer with each mesh's MeshRange
		std::pair<MeshHandle, ShaderBufferHandle> _loadSharedMesh(const ResourceManagers& resourceManagers) {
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
				meshRanges[i].mBounds = computeBounds(geometry, meshRanges[i]); // TODO - replace with gltf's node min/max when using real content

				// Clean up raw data
				for (auto&& [type, buffer] : meshes[i]->mVertexBuffers) {
					delete[] buffer.mData;
				}
				delete[] meshes[i]->mElementBuffer->mData;
			}

			if (geometry.mIndices.empty()) {
				NEO_LOG_W("No geometry was packed");
				return { MeshHandle{}, ShaderBufferHandle{} };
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

			ShaderBufferLoadDetails rangeDetails;
			rangeDetails.mByteSize = static_cast<uint32_t>(meshRanges.size() * sizeof(MeshRange));
			rangeDetails.mData = reinterpret_cast<const uint8_t*>(meshRanges.data());

			return {
				resourceManagers.mMeshManager.asyncLoad(HashedString("Shared Geometry"), details),
				resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Mesh Ranges"), rangeDetails)
			};
		}

		// Index into the ranges from _loadSharedMesh, or -1 if the mesh isn't in there
		// TODO - need a new solution once we get to real content
		int _findMesh(const MeshHandle& mesh) {
			for (int i = 0; i < kNumMeshes; i++) {
				if (mesh == MeshHandle(HashedString(kMeshNames[i]))) {
					return i;
				}
			}
			return -1;
		}

		// Index of this material in the list. Adds it if no equal one is in there yet
		// TODO - need a new solution once we get to real content
		uint32_t _findOrAddMaterial(std::vector<MaterialData>& materials, const MaterialComponent& material) {
			if (materials.empty()) {
				materials.push_back(MaterialData{ material.mAlbedoColor });
			}

			for (size_t i = 0; i < materials.size(); i++) {
				if (materials[i].mAlbedo == material.mAlbedoColor) { // TODO - use some specialized comparator between GPU MaterialData and ECS/CPU MaterialComponent.. or concot some deduplication or drain system between the two that also handles material updates
					return static_cast<uint32_t>(i);
				}
			}

			materials.push_back(MaterialData{ material.mAlbedoColor });
			return static_cast<uint32_t>(materials.size() - 1);
		}

		// Snapshots every object entity into GPU buffers, and gives each one an ObjectSlotComponent
		// The buffers only exist while the GPU driven path is drawing, because unused ones are evicted after a few frames
		// Anything that moves afterwards is handled by CollectObjectUpdatesSystem and scatterObjects
		GPUSceneComponent _loadScene(ECS& ecs, const ResourceManagers& resourceManagers) {
			GPUSceneComponent scene;
			std::tie(scene.mMesh, scene.mMeshRanges) = _loadSharedMesh(resourceManagers);

			std::vector<ObjectData> objects;
			std::vector<MaterialData> materialData; // Distinct ones only
			for (auto&& [entity, spatial, meshComponent, material] : ecs.getView<SpatialComponent, MeshComponent, MaterialComponent>().each()) {
				const int meshIndex = _findMesh(meshComponent.mMeshHandle);
				if (meshIndex < 0) {
					continue;
				}

				// TODO - live material edits: the link from entity to material is only made here, see MaterialData.hpp
				const uint32_t materialIndex = _findOrAddMaterial(materialData, material);

				uint32_t slot = static_cast<uint32_t>(objects.size());
				ecs.addComponent<ObjectSlotComponent>(entity, slot);
				objects.push_back(ObjectData{ spatial.getModelMatrix(), static_cast<uint32_t>(meshIndex), materialIndex });
			}
			scene.mNumObjects = static_cast<uint32_t>(objects.size());
			if (objects.empty()) {
				NEO_LOG_W("No objects to draw");
				return scene;
			}

			// Per-object data - essentially stripping the ECS components down to just the per-draw-relevant bits
			ShaderBufferLoadDetails objectDetails;
			objectDetails.mByteSize = static_cast<uint32_t>(objects.size() * sizeof(ObjectData));
			objectDetails.mData = reinterpret_cast<const uint8_t*>(objects.data());
			scene.mObjects = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Objects"), objectDetails);

			// Per-material data, shared between objects
			scene.mNumMaterials = static_cast<uint32_t>(materialData.size());
			ShaderBufferLoadDetails materialDetails;
			materialDetails.mByteSize = static_cast<uint32_t>(materialData.size() * sizeof(MaterialData));
			materialDetails.mData = reinterpret_cast<const uint8_t*>(materialData.data());
			scene.mMaterials = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Materials"), materialDetails);

			// Incremental updates to Objects buffer
			// TODO - should this be moved to the update system?
			const std::vector<ObjectUpdate> updates(objects.size()); // Prep for worst case, where every object moves
			ShaderBufferLoadDetails updateDetails;
			updateDetails.mByteSize = static_cast<uint32_t>(updates.size() * sizeof(ObjectUpdate));
			updateDetails.mData = reinterpret_cast<const uint8_t*>(updates.data());
			scene.mUpdates = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Object Updates"), updateDetails);

			// Filled by buildCommands every frame. Zeroes until then, which draw nothing
			// TODO - ownership is weird. This could live in the actual renderer module
			const std::vector<DrawCommand> commands(objects.size()); // Prep for worst-case, all objects are drawn
			ShaderBufferLoadDetails commandDetails;
			commandDetails.mByteSize = static_cast<uint32_t>(commands.size() * sizeof(DrawCommand));
			commandDetails.mData = reinterpret_cast<const uint8_t*>(commands.data());
			scene.mCommands = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Commands"), commandDetails);

			// How many commands buildCommands wrote
			const uint32_t drawCount = 0;
			ShaderBufferLoadDetails drawCountDetails;
			drawCountDetails.mByteSize = sizeof(drawCount);
			drawCountDetails.mData = reinterpret_cast<const uint8_t*>(&drawCount);
			scene.mDrawCount = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Draw Count"), drawCountDetails);

			return scene;
		}
	}

	IDemo::Config Demo::getConfig() const {
		IDemo::Config config;
		config.name = "GPU Driven";
		return config;
	}

	void Demo::init(ECS& ecs, ResourceManagers& resourceManagers) {
		NEO_UNUSED(resourceManagers);

		ecs.submitEntity(std::move(ECS::EntityBuilder{}.attachComponent<GPUDrivenParamsComponent>()));

		/* Camera */
		{
			ecs.submitEntity(std::move(ECS::EntityBuilder{}
				.attachComponent<TagComponent>("Camera")
				.attachComponent<SpatialComponent>(glm::vec3(0.f, 0.f, 110.f), glm::vec3(1.f))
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

		/* Objects */
		_createEntities(ecs);

		/* Systems - order matters! */
		ecs.addSystem<CameraControllerSystem>();
		ecs.addSystem<RotationSystem>();
		ecs.addSystem<CollectObjectUpdatesSystem>(); // Last, after everything that moves objects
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
		// The scene shows up a frame after the box is ticked, so keep using the ECS pipeline until then
		if (params.mGPUDriven && ecs.has<GPUSceneComponent>()) {
			scatterObjects(renderPasses);

			// TODO - move PV extraction to buildCommands once freeze debugging is gone
			const glm::mat4 PV = ecs.cGetComponent<CameraComponent>(cameraEntity)->getProj() * cameraSpatial.getView();
			buildCommands(renderPasses, params.mFreezeCulling ? params.mFrozenCullPV : PV);
			drawObjects(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity);
		}
		else {
			drawPhong<OpaqueComponent>(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity);
		}
	}

	void Demo::imGuiEditor(ECS& ecs, ResourceManagers& resourceManagers) {
		if (auto paramsView = ecs.getComponent<GPUDrivenParamsComponent>()) {
			auto& params = std::get<1>(*paramsView);
			if (ImGui::Checkbox("GPU driven", &params.mGPUDriven)) {
				// The entities stay either way. Only the GPU copy of them comes and goes
				if (params.mGPUDriven) {
					ecs.submitEntity(std::move(ECS::EntityBuilder{}.attachComponent<GPUSceneComponent>(_loadScene(ecs, resourceManagers))));
				}
				else {
					for (auto&& [entity, scene] : ecs.getView<GPUSceneComponent>().each()) {
						// asyncLoad returns an existing buffer as is, so a quick re-tick would get these stale transforms back
						resourceManagers.mShaderBufferManager.discard(scene.mObjects);
						resourceManagers.mShaderBufferManager.discard(scene.mMaterials);
						resourceManagers.mShaderBufferManager.discard(scene.mCommands);
						resourceManagers.mShaderBufferManager.discard(scene.mDrawCount);
						resourceManagers.mShaderBufferManager.discard(scene.mMeshRanges);
						resourceManagers.mShaderBufferManager.discard(scene.mUpdates);
						ecs.removeEntity(entity);
					}
					// Slots mean nothing without the buffer they point into
					for (auto&& [entity, slot] : ecs.getView<ObjectSlotComponent>().each()) {
						NEO_UNUSED(slot);
						ecs.removeComponent<ObjectSlotComponent>(entity);
					}
				}
			}

			// Fly out after ticking this to see what was culled
			if (params.mGPUDriven && ImGui::Checkbox("Freeze culling", &params.mFreezeCulling) && params.mFreezeCulling) {
				if (auto cameraView = ecs.getSingleView<MainCameraComponent, CameraComponent, SpatialComponent>()) {
					auto&& [entity, _, camera, spatial] = *cameraView;
					params.mFrozenCullPV = camera.getProj() * spatial.getView();
				}
			}
		}
		if (auto sceneView = ecs.cGetComponent<GPUSceneComponent>()) {
			const auto& scene = std::get<1>(*sceneView);
			ImGui::Text("Objects: %u", scene.mNumObjects);
			ImGui::Text("Materials: %u", scene.mNumMaterials);
			ImGui::Text("Moved: %u", scene.mNumUpdates);
		}
	}
}
