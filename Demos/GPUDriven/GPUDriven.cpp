#include "GPUDriven.hpp"
#include "BuildCommands.hpp"
#include "CollectObjectUpdatesSystem.hpp"
#include "DrawObjects.hpp"
#include "GPUDrawCommands.hpp"
#include "GPUDrivenParamsComponent.hpp"
#include "GPUMaterials.hpp"
#include "GPUMeshes.hpp"
#include "GPUObjects.hpp"
#include "GPUTextures.hpp"
#include "ObjectSlotComponent.hpp"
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
#include <memory>
#include <utility>
#include <vector>

using namespace neo;

/* Game object definitions */

namespace GPUDriven {

	namespace {
		const glm::ivec3 kGridSize(20, 20, 25); // 10,000 total
		constexpr float kGridSpacing = 3.f;
		constexpr int kColorSteps = 4; // Per axis, so 64 distinct colors

		constexpr const char* kMeshNames[] = { "cube", "sphere", "icosahedron" };
		constexpr int kNumMeshes = static_cast<int>(std::size(kMeshNames));

		// Different sizes on purpose. Bindless doesn't care, a texture array would
		constexpr const char* kTextureFiles[] = { "grid.png", "decal.png", "mr_krab.png" };
		constexpr int kNumTextures = static_cast<int>(std::size(kTextureFiles));

		void _createEntities(ECS& ecs, const ResourceManagers& resourceManagers) {
			std::array<TextureHandle, kNumTextures + 1> albedoMaps; // The last one stays invalid, for objects without a texture
			for (int i = 0; i < kNumTextures; i++) {
				TextureFormat format;
				format.mMipCount = 7; // All that the smallest one has room for
				albedoMaps[i] = resourceManagers.mTextureManager.asyncLoad(HashedString(kTextureFiles[i]), TextureFiles{ { kTextureFiles[i] }, format });
			}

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
						material.mAlbedoMap = albedoMaps[(x + 2 * y + z) % albedoMaps.size()];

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

		// The raw vertices behind kMeshNames, in the same order. Free them with _freeMeshes
		std::vector<std::unique_ptr<MeshLoadDetails>> _generateMeshes() {
			// The same generators and arguments as Engine::_createPrefabs
			// Need to call these directly to extract the raw vert data
			std::vector<std::unique_ptr<MeshLoadDetails>> meshes;
			meshes.push_back(prefabs::generateCube());
			meshes.push_back(prefabs::generateSphere(2));
			meshes.push_back(prefabs::generateIcosahedron());
			NEO_ASSERT(meshes.size() == kNumMeshes, "Every mesh in kMeshNames needs a generator");
			return meshes;
		}

		void _freeMeshes(std::vector<std::unique_ptr<MeshLoadDetails>>& meshes) {
			for (auto& mesh : meshes) {
				for (auto&& [type, buffer] : mesh->mVertexBuffers) {
					delete[] buffer.mData;
				}
				delete[] mesh->mElementBuffer->mData;
			}
			meshes.clear();
		}

		// Index into kMeshNames, which is also the index of its MeshRange, or -1 if the mesh isn't in there
		// TODO - need a new solution once we get to real content
		int _findMesh(const MeshHandle& mesh) {
			for (int i = 0; i < kNumMeshes; i++) {
				if (mesh == MeshHandle(HashedString(kMeshNames[i]))) {
					return i;
				}
			}
			return -1;
		}

		// Snapshots every object entity into GPU buffers, and gives each one an ObjectSlotComponent
		// Walks the entities, then hands the results to each GPU* component. One entity holds all of them
		// The buffers only exist while the GPU driven path is drawing, because unused ones are evicted after a few frames
		// Anything that moves afterwards is handled by CollectObjectUpdatesSystem and scatterObjects
		void _loadScene(ECS& ecs, const ResourceManagers& resourceManagers) {
			std::vector<ObjectData> objects;
			std::vector<MaterialData> materials; // Distinct ones only
			std::vector<TextureHandle> textures; // Distinct ones only
			for (auto&& [entity, spatial, meshComponent, material] : ecs.getView<SpatialComponent, MeshComponent, MaterialComponent>().each()) {
				const int meshIndex = _findMesh(meshComponent.mMeshHandle);
				if (meshIndex < 0) {
					continue;
				}

				// TODO - WORKAROUND: the material should already know its texture's index, see GPUTextures.hpp
				// A texture that hasn't loaded by now is left out until the checkbox is toggled
				const uint32_t albedoTexture = resourceManagers.mTextureManager.isValid(material.mAlbedoMap) ? findOrAddTexture(textures, material.mAlbedoMap) : kNoTexture;
				// TODO - live material edits: the link from entity to material is only made here, see MaterialData.hpp
				const uint32_t materialIndex = findOrAddMaterial(materials, MaterialData{ material.mAlbedoColor, albedoTexture });

				uint32_t slot = static_cast<uint32_t>(objects.size());
				ecs.addComponent<ObjectSlotComponent>(entity, slot);
				objects.push_back(ObjectData{ spatial.getModelMatrix(), static_cast<uint32_t>(meshIndex), materialIndex });
			}
			if (objects.empty()) {
				NEO_LOG_W("No objects to draw");
				return;
			}

			auto meshes = _generateMeshes();
			ecs.submitEntity(std::move(ECS::EntityBuilder{}
				.attachComponent<GPUMeshesComponent>(createGPUMeshes(resourceManagers, meshes))
				.attachComponent<GPUTexturesComponent>(createGPUTextures(resourceManagers, std::move(textures)))
				.attachComponent<GPUMaterialsComponent>(createGPUMaterials(resourceManagers, materials))
				.attachComponent<GPUObjectsComponent>(createGPUObjects(resourceManagers, objects))
				.attachComponent<GPUDrawCommandsComponent>(createGPUDrawCommands(resourceManagers, static_cast<uint32_t>(objects.size()))) // Worst case, every object is visible
			));
			_freeMeshes(meshes);
		}

		void _discardScene(ECS& ecs, const ResourceManagers& resourceManagers) {
			for (auto&& [entity, meshes, textures, materials, objects, drawCommands] : ecs.getView<GPUMeshesComponent, GPUTexturesComponent, GPUMaterialsComponent, GPUObjectsComponent, GPUDrawCommandsComponent>().each()) {
				discardGPUMeshes(resourceManagers, meshes);
				discardGPUTextures(resourceManagers, textures);
				discardGPUMaterials(resourceManagers, materials);
				discardGPUObjects(resourceManagers, objects);
				discardGPUDrawCommands(resourceManagers, drawCommands);
				ecs.removeEntity(entity);
			}
			// Slots mean nothing without the buffer they point into
			for (auto&& [entity, slot] : ecs.getView<ObjectSlotComponent>().each()) {
				NEO_UNUSED(slot);
				ecs.removeComponent<ObjectSlotComponent>(entity);
			}
		}
	}

	IDemo::Config Demo::getConfig() const {
		IDemo::Config config;
		config.name = "GPU Driven";
		return config;
	}

	void Demo::init(ECS& ecs, ResourceManagers& resourceManagers) {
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
		_createEntities(ecs, resourceManagers);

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
		if (params.mGPUDriven && ecs.has<GPUObjectsComponent>()) {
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
					_loadScene(ecs, resourceManagers);
				}
				else {
					_discardScene(ecs, resourceManagers);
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
		if (auto sceneView = std::as_const(ecs).getSingleView<GPUObjectsComponent, GPUMaterialsComponent, GPUTexturesComponent>()) {
			const auto& [_, objects, materials, textures] = *sceneView;
			ImGui::Text("Objects: %u", objects.mNumObjects);
			ImGui::Text("Materials: %u", materials.mNumMaterials);
			ImGui::Text("Textures: %u", textures.mNumTextures);
			ImGui::Text("Moved: %u", objects.mNumUpdates);
		}
	}
}
