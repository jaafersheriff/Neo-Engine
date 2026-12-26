#include "GPUDriven.hpp"
#include "BuildCommands.hpp"
#include "CollectObjectUpdatesSystem.hpp"
#include "DrawObjects.hpp"
#include "GPUDrivenParamsComponent.hpp"
#include "GPUSceneComponent.hpp"
#include "ObjectSlotComponent.hpp"
#include "ScatterObjects.hpp"
#include "Engine/Engine.hpp"

#include "ECS/ECS.hpp"
#include "ECS/Component/CameraComponent/CameraComponent.hpp"
#include "ECS/Component/CameraComponent/CameraControllerComponent.hpp"
#include "ECS/Component/CameraComponent/MainCameraComponent.hpp"
#include "ECS/Component/CollisionComponent/BoundingBoxComponent.hpp"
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

#include "Loader/GLTFImporter.hpp"
#include "Loader/Loader.hpp"

#include "Util/HashedString.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <memory>
#include <optional>
#include <utility>
#include <vector>

using namespace neo;

/* Game object definitions */

namespace GPUDriven {

	namespace {
		// The meshes and entities show up over the next few frames, once the loading job gets to them
		void _loadSponza(ECS& ecs, ResourceManagers& resourceManagers, MeshTable& meshes) {
			Loader::loadGltfScene(ecs, resourceManagers, "Sponza/Sponza.gltf", glm::scale(glm::mat4(1.f), glm::vec3(1.6f)),
				[&meshes](ECS& ecs, const GLTFImporter::MeshNode& node) {
					// DEFERRED - 6d: alpha tested and transparent objects need their own passes
					if (node.mAlphaMode != GLTFImporter::MeshNode::AlphaMode::Opaque) {
						return;
					}

					// The sphere around the box. Looser than one fitted to the vertices, but glTF gives us the box for free
					const glm::vec4 bounds((node.mMin + node.mMax) / 2.f, glm::distance(node.mMin, node.mMax) / 2.f);
					meshes.add(node.mMeshHandle, node.mMeshDetails, bounds);

					ECS::EntityBuilder builder;
					if (!node.mName.empty()) {
						builder.attachComponent<TagComponent>(node.mName);
					}
					builder.attachComponent<SpatialComponent>(node.mSpatial)
						.attachComponent<MeshComponent>(node.mMeshHandle)
						.attachComponent<BoundingBoxComponent>(node.mMin, node.mMax)
						.attachComponent<PhongRenderComponent>()
						.attachComponent<OpaqueComponent>()
						.attachComponent<MaterialComponent>(node.mMaterial);
					ecs.submitEntity(std::move(builder));
				});
		}

		// Snapshots every object entity into GPU buffers, and gives each one an ObjectSlotComponent
		// Walks the entities, then hands the results to each part of the scene. One entity carries the handles
		// The buffers only exist while the GPU driven path is drawing, because unused ones are evicted after a few frames
		// Anything that moves afterwards is handled by CollectObjectUpdatesSystem and scatterObjects
		//
		// TEMPORARY - a one-off walk over everything. Long term, a listener on the components that hold GPU data queues up
		// what changed, and a drain writes only that to the tables. Keep logic out of here: what should last goes in a table
		// DEFERRED - 6d: takes every object, whatever its pass type. Sort them by pass here
		void _loadScene(ECS& ecs, const ResourceManagers& resourceManagers, GPUScene& scene) {
			std::vector<ObjectData> objects;
			std::vector<MaterialData> materials; // Distinct ones only
			std::vector<TextureHandle> textures; // Distinct ones only
			for (auto&& [entity, spatial, meshComponent, material] : ecs.getView<SpatialComponent, MeshComponent, MaterialComponent>().each()) {
				const std::optional<uint32_t> meshIndex = scene.mMeshes.find(meshComponent.mMeshHandle);
				if (!meshIndex) {
					continue;
				}

				// TODO - WORKAROUND: the material should already know its texture's index, see GPUTextures.hpp
				// A texture that hasn't loaded by now is left out until the checkbox is toggled
				const uint32_t albedoTexture = resourceManagers.mTextureManager.isValid(material.mAlbedoMap) ? findOrAddTexture(textures, material.mAlbedoMap) : kNoTexture;
				// TODO - live material edits: the link from entity to material is only made here, see MaterialData.hpp
				const uint32_t materialIndex = findOrAddMaterial(materials, MaterialData{ material.mAlbedoColor, albedoTexture });

				uint32_t slot = static_cast<uint32_t>(objects.size());
				ecs.addComponent<ObjectSlotComponent>(entity, slot);
				objects.push_back(ObjectData{ spatial.getModelMatrix(), *meshIndex, materialIndex });
			}
			if (objects.empty()) {
				NEO_LOG_W("No objects to draw");
				return;
			}

			GPUSceneComponent component;
			component.mHandles.mMeshes = scene.mMeshes.upload(resourceManagers);
			component.mHandles.mTextures = createGPUTextures(resourceManagers, std::move(textures));
			component.mHandles.mMaterials = createGPUMaterials(resourceManagers, materials);
			component.mHandles.mObjects = createGPUObjects(resourceManagers, objects);
			component.mHandles.mDrawCommands = createGPUDrawCommands(resourceManagers, static_cast<uint32_t>(objects.size())); // Worst case, every object is visible
			ecs.submitEntity(std::move(ECS::EntityBuilder{}.attachComponent<GPUSceneComponent>(component)));
		}

		void _discardScene(ECS& ecs, const ResourceManagers& resourceManagers, GPUScene& scene) {
			scene.mMeshes.discard(resourceManagers);
			if (auto sceneView = ecs.getComponent<GPUSceneComponent>()) {
				const auto& [entity, component] = *sceneView;
				discardGPUTextures(resourceManagers, component.mHandles.mTextures);
				discardGPUMaterials(resourceManagers, component.mHandles.mMaterials);
				discardGPUObjects(resourceManagers, component.mHandles.mObjects);
				discardGPUDrawCommands(resourceManagers, component.mHandles.mDrawCommands);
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

		mScene = std::make_unique<GPUScene>();

		/* Camera */
		{
			ecs.submitEntity(std::move(ECS::EntityBuilder{}
				.attachComponent<TagComponent>("Camera")
				.attachComponent<SpatialComponent>(glm::vec3(0.f, 2.f, 0.f), glm::vec3(1.f))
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
		_loadSponza(ecs, resourceManagers, mScene->mMeshes);

		/* Systems - order matters! */
		ecs.addSystem<CameraControllerSystem>();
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
		const auto sceneView = ecs.cGetComponent<GPUSceneComponent>();
		if (params.mGPUDriven && sceneView) {
			const GPUSceneHandles& scene = std::get<1>(*sceneView).mHandles;
			scatterObjects(renderPasses, scene.mObjects);

			// TODO - move PV extraction to buildCommands once freeze debugging is gone
			const glm::mat4 PV = ecs.cGetComponent<CameraComponent>(cameraEntity)->getProj() * cameraSpatial.getView();
			buildCommands(renderPasses, scene.mMeshes, scene.mObjects, scene.mDrawCommands, params.mFreezeCulling ? params.mFrozenCullPV : PV);
			drawObjects(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity, scene);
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
					_loadScene(ecs, resourceManagers, *mScene);
				}
				else {
					_discardScene(ecs, resourceManagers, *mScene);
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
			const GPUSceneHandles& scene = std::get<1>(*sceneView).mHandles;
			ImGui::Text("Objects: %u", scene.mObjects.mNumObjects);
			ImGui::Text("Materials: %u", scene.mMaterials.mNumMaterials);
			ImGui::Text("Textures: %u", scene.mTextures.mNumTextures);
			ImGui::Text("Moved: %u", scene.mObjects.mNumUpdates);
		}
	}

	void Demo::destroy() {
		mScene.reset();
	}
}
