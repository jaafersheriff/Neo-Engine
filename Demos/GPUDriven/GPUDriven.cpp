#include "GPUDriven.hpp"
#include "GPUDrivenParamsComponent.hpp"
#include "Passes/BuildCommands.hpp"
#include "Passes/DrawObjectShadows.hpp"
#include "Passes/DrawObjects.hpp"
#include "Passes/ScatterObjects.hpp"
#include "Passes/SortCommands.hpp"
#include "Scene/CollectObjectUpdatesSystem.hpp"
#include "Scene/ExtractObjects.hpp"
#include "Scene/GPUSceneComponent.hpp"
#include "Scene/ObjectSlotComponent.hpp"
#include "Engine/Engine.hpp"

#include "ECS/ECS.hpp"
#include "ECS/Component/CameraComponent/CameraComponent.hpp"
#include "ECS/Component/CameraComponent/CameraControllerComponent.hpp"
#include "ECS/Component/CameraComponent/FrustumFitReceiverComponent.hpp"
#include "ECS/Component/CameraComponent/FrustumFitSourceComponent.hpp"
#include "ECS/Component/CameraComponent/MainCameraComponent.hpp"
#include "ECS/Component/CollisionComponent/BoundingBoxComponent.hpp"
#include "ECS/Component/EngineComponents/TagComponent.hpp"
#include "ECS/Component/HardwareComponent/ViewportDetailsComponent.hpp"
#include "ECS/Component/LightComponent/LightComponent.hpp"
#include "ECS/Component/RenderingComponent/AlphaTestComponent.hpp"
#include "ECS/Component/RenderingComponent/DoubleSidedComponent.hpp"
#include "ECS/Component/RenderingComponent/OpaqueComponent.hpp"
#include "ECS/Component/RenderingComponent/MeshComponent.hpp"
#include "ECS/Component/RenderingComponent/MaterialComponent.hpp"
#include "ECS/Component/RenderingComponent/ForwardPBRRenderComponent.hpp"
#include "ECS/Component/RenderingComponent/ShadowCasterRenderComponent.hpp"
#include "ECS/Component/RenderingComponent/ShadowMapComponents.hpp"
#include "ECS/Component/RenderingComponent/SingleSidedComponent.hpp"
#include "ECS/Component/RenderingComponent/TransparentComponent.hpp"
#include "ECS/Component/SpatialComponent/SpatialComponent.hpp"

#include "ECS/Systems/CameraSystems/CameraControllerSystem.hpp"
#include "ECS/Systems/CameraSystems/CSMFittingSystem.hpp"

#include "Renderer/RenderingSystems/BloomRenderer.hpp"
#include "Renderer/RenderingSystems/CSMShadowRenderer.hpp"
#include "Renderer/RenderingSystems/ForwardPBRRenderer.hpp"
#include "Renderer/RenderingSystems/FXAARenderer.hpp"
#include "Renderer/RenderingSystems/SkyboxRenderer.hpp"
#include "Renderer/RenderingSystems/TonemapRenderer.hpp"
#include "GLBackend/Framebuffer.hpp"
#include "Renderer/RenderingSystems/RenderPass.hpp"

#include "Loader/GLTFImporter.hpp"
#include "Loader/Loader.hpp"

#include "Util/HashedString.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <memory>
#include <utility>

using namespace neo;

/* Game object definitions */

namespace GPUDriven {

	namespace {
		// The meshes and entities show up over the next few frames, once the loading job gets to them
		void _loadBistro(ECS& ecs, ResourceManagers& resourceManagers, MeshTable& meshes) {
			Loader::loadGltfScene(ecs, resourceManagers, "Bistro/bistro_metalrough.gltf", glm::mat4(1.f),
				[&meshes](ECS& ecs, const GLTFImporter::MeshNode& node) {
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
						.attachComponent<ForwardPBRRenderComponent>()
						.attachComponent<MaterialComponent>(node.mMaterial);
					// Transparent objects cast no shadows in either mode
					// Only drawCSMShadows looks at ShadowCasterRenderComponent. drawObjectShadows draws the opaque and alpha test buckets
					switch (node.mAlphaMode) {
					case GLTFImporter::MeshNode::AlphaMode::Transparent:
						builder.attachComponent<TransparentComponent>();
						break;
					case GLTFImporter::MeshNode::AlphaMode::AlphaTest:
						builder.attachComponent<AlphaTestComponent>();
						builder.attachComponent<ShadowCasterRenderComponent>();
						break;
					default:
						builder.attachComponent<OpaqueComponent>();
						builder.attachComponent<ShadowCasterRenderComponent>();
						break;
					}
					if (node.mDoubleSided) {
						builder.attachComponent<DoubleSidedComponent>();
					}
					else {
						builder.attachComponent<SingleSidedComponent>();
					}
					ecs.submitEntity(std::move(builder));
				});
		}

		// The tables' buffers never evict, so _discardScene is what frees them
		void _createScene(ECS& ecs, const ResourceManagers& resourceManagers, GPUScene& scene) {
			// One bucket per multi-draw in Demo::render. drawObjects and drawObjectShadows find theirs with the same component list
			// TODO - the caller shouldn't declare a bucket per side. Once drawObjects and _drawCascadePass split by DoubleSidedComponent and SingleSidedComponent internally,
			// the side buckets should come from the same place, so a DrawLayout only names Opaque, AlphaTest, Transparent, etc
			DrawLayout drawLayout;
			drawLayout.add<OpaqueComponent, SingleSidedComponent>();
			drawLayout.add<OpaqueComponent, DoubleSidedComponent>();
			drawLayout.add<AlphaTestComponent, SingleSidedComponent>();
			drawLayout.add<AlphaTestComponent, DoubleSidedComponent>();
			drawLayout.add<TransparentComponent, SingleSidedComponent>();
			drawLayout.add<TransparentComponent, DoubleSidedComponent>();
			extractObjects(ecs, resourceManagers, scene, drawLayout);
			if (scene.mObjects.size() == 0) {
				NEO_LOG_W("No objects to draw");
				return;
			}

			GPUSceneComponent component;
			component.mHandles = scene.upload(resourceManagers);
			ecs.submitEntity(std::move(ECS::EntityBuilder{}.attachComponent<GPUSceneComponent>(component)));
		}

		void _discardScene(ECS& ecs, const ResourceManagers& resourceManagers, GPUScene& scene) {
			scene.discard(resourceManagers);
			if (auto sceneView = ecs.getComponent<GPUSceneComponent>()) {
				ecs.removeEntity(std::get<0>(*sceneView));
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
		GPUDrivenParamsComponent params;
		params.mBloomParams.mLuminanceThreshold = 0.45f;
		ecs.submitEntity(std::move(ECS::EntityBuilder{}.attachComponent<GPUDrivenParamsComponent>(params)));

		mScene = std::make_unique<GPUScene>();

		/* Camera */
		{
			// Where Bistro's own camera sits, looking down the street
			SpatialComponent spatial(glm::vec3(-26.4f, 3.2f, 11.2f), glm::vec3(1.f));
			spatial.setLookDir(glm::vec3(0.96f, -0.03f, 0.29f));
			ecs.submitEntity(std::move(ECS::EntityBuilder{}
				.attachComponent<TagComponent>("Camera")
				.attachComponent<SpatialComponent>(spatial)
				.attachComponent<CameraComponent>(0.25f, 100.f, CameraComponent::Perspective{ 45.f, 1.f })
				.attachComponent<CameraControllerComponent>(0.4f, 7.f)
				.attachComponent<MainCameraComponent>()
				.attachComponent<FrustumFitSourceComponent>()
			));
		}

		/* Light */
		{
			SpatialComponent spatial(glm::vec3(0.f), glm::vec3(1.f));
			spatial.setLookDir(glm::vec3(-0.08f, -0.98f, -0.13f));
			CSMShadowMapComponent csmShadowMap(2048, resourceManagers.mTextureManager);
			ecs.submitEntity(std::move(ECS::EntityBuilder{}
				.attachComponent<TagComponent>("Light")
				.attachComponent<SpatialComponent>(spatial)
				.attachComponent<LightComponent>(glm::vec3(0.922f, 0.847f, 0.643f), 4.f * glm::pi<float>())
				.attachComponent<MainLightComponent>()
				.attachComponent<DirectionalLightComponent>()
				// Only for CSMFittingSystem and extractCSMShadowInfo, which look for one. The cascades get their own cameras
				.attachComponent<CameraComponent>(-1.f, 1000.f, CameraComponent::Orthographic{ glm::vec2(-100.f, 100.f), glm::vec2(-100.f, 100.f) })
				.attachComponent<CSMShadowMapComponent>(csmShadowMap)
				.attachComponent<FrustumFitReceiverComponent>(15.f) // Extends each cascade's depth range, so casters outside its bounds still land in it
			));
			for (auto& csmCamera : createCSMCameras()) {
				ecs.submitEntity(std::move(csmCamera));
			}
		}

		/* Skybox */
		{
			ecs.submitEntity(std::move(ECS::EntityBuilder{}
				.attachComponent<TagComponent>("Skybox")
				.attachComponent<SkyboxComponent>(resourceManagers.mTextureManager.asyncLoad("skybox", TextureFiles{
					{
						"envmap_miramar/miramar_ft.tga", 
						"envmap_miramar/miramar_bk.tga", 
						"envmap_miramar/miramar_up.tga", 
						"envmap_miramar/miramar_dn.tga", 
						"envmap_miramar/miramar_rt.tga", 
						"envmap_miramar/miramar_lf.tga" 
					},
					TextureFormat{
						types::texture::Target::TextureCube,
						types::InternalFormats::RGBA8_UNORM,
						TextureFilter {
							types::texture::Filters::Linear,
							types::texture::Filters::Linear,
							types::texture::Filters::Linear
						},
						TextureWrap {
							types::texture::Wraps::Clamp,
							types::texture::Wraps::Clamp,
							types::texture::Wraps::Clamp
						},
						types::ByteFormats::Float,
						7
					}
					}))
			));
		}

		/* Objects */
		_loadBistro(ecs, resourceManagers, mScene->mMeshTable);

		/* Systems - order matters! */
		ecs.addSystem<CameraControllerSystem>();
		ecs.addSystem<CSMFittingSystem>(); // After the camera moves, so the cascades fit this frame's view
		ecs.addSystem<CollectObjectUpdatesSystem>(); // Last, after everything that moves objects
	}

	void Demo::render(RenderPasses& renderPasses, const ResourceManagers& resourceManagers, const ECS& ecs, const TextureHandle& outputColor, const TextureHandle& outputDepth) {
		const auto [cameraEntity, _, cameraSpatial] = *ecs.getSingleView<MainCameraComponent, SpatialComponent>();
		auto viewport = std::get<1>(*ecs.cGetComponent<ViewportDetailsComponent>());

		// Linear HDR, which tonemap converts to sRGB for the output
		TextureHandle sceneColor = resourceManagers.mTextureManager.asyncLoad("Scene Color",
			TextureBuilder{}
			.setFormat(TextureFormat{ types::texture::Target::Texture2D, types::InternalFormats::RGBA16_F })
			.setDimension(glm::u16vec3(viewport.mSize.x, viewport.mSize.y, 0))
		);
		if (resourceManagers.mTextureManager.isValid(sceneColor)) {
			const Texture& sceneColorTexture = resourceManagers.mTextureManager.resolve(sceneColor);
			if (sceneColorTexture.mWidth != viewport.mSize.x || sceneColorTexture.mHeight != viewport.mSize.y) {
				resourceManagers.mTextureManager.discard(sceneColor);
				return;
			}
		}

		auto sceneTargetHandle = resourceManagers.mFramebufferManager.asyncLoad(
			"Scene Target",
			FramebufferExternalAttachments{
				FramebufferAttachment{sceneColor},
				FramebufferAttachment{outputDepth},
			},
			resourceManagers.mTextureManager
		);
		renderPasses.clear(sceneTargetHandle, types::framebuffer::AttachmentBit::Color | types::framebuffer::AttachmentBit::Depth, glm::vec4(0.f, 0.f, 0.f, 1.f), "Clear Scene Target");

		const ECS::Entity lightEntity = std::get<0>(*ecs.getSingleView<MainLightComponent, CSMShadowMapComponent>());
		const auto& params = std::get<1>(*ecs.cGetComponent<GPUDrivenParamsComponent>());
		// The scene shows up a frame after the box is ticked, so keep using the ECS pipeline until then
		const auto sceneView = ecs.cGetComponent<GPUSceneComponent>();
		if (params.mGPUDriven && sceneView) {
			const GPUSceneHandles& scene = std::get<1>(*sceneView).mHandles;
			scatterObjects(renderPasses, scene.mObjects);
			drawObjectShadows(renderPasses, resourceManagers, ecs, lightEntity, scene);

			// TODO - move PV extraction to buildCommands once freeze debugging is gone
			const glm::mat4 PV = ecs.cGetComponent<CameraComponent>(cameraEntity)->getProj() * cameraSpatial.getView();
			const GPUDrawCommandHandles drawCommands = buildCommands(renderPasses, resourceManagers, scene.mMeshes, scene.mObjects, params.mFreezeCulling ? params.mFrozenCullPV : PV, "Camera");
			// TODO - one drawObjects call per pass component, once drawObjects handles DoubleSidedComponent and SingleSidedComponent internally
			drawObjects<OpaqueComponent, SingleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity, scene, drawCommands);
			drawObjects<OpaqueComponent, DoubleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity, scene, drawCommands);
			drawObjects<AlphaTestComponent, SingleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity, scene, drawCommands);
			drawObjects<AlphaTestComponent, DoubleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity, scene, drawCommands);
			// buildCommands packs the transparent commands in atomicAdd order, which changes every frame. sortCommands orders them far to near by view depth
			// TODO - view depth flips the order of decals layered on one surface as the camera moves. A sort priority per object, compared before depth, would keep the authored layering
			// glTF has no such field, so the priority needs a source first, such as a value on TransparentComponent set by the loader or the scene
			sortCommands<TransparentComponent, SingleSidedComponent>(renderPasses, scene, drawCommands, cameraSpatial.getPosition(), cameraSpatial.getLookDir());
			sortCommands<TransparentComponent, DoubleSidedComponent>(renderPasses, scene, drawCommands, cameraSpatial.getPosition(), cameraSpatial.getLookDir());
			drawObjects<TransparentComponent, SingleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity, scene, drawCommands);
			drawObjects<TransparentComponent, DoubleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity, scene, drawCommands);
		}
		else {
			// TODO - one call per pass component, once neo::drawCSMShadows and neo::drawForwardPBR handle DoubleSidedComponent and SingleSidedComponent internally
			drawCSMShadows<OpaqueComponent, SingleSidedComponent>(renderPasses, resourceManagers, ecs, lightEntity, true);
			drawCSMShadows<OpaqueComponent, DoubleSidedComponent>(renderPasses, resourceManagers, ecs, lightEntity);
			drawCSMShadows<AlphaTestComponent, SingleSidedComponent>(renderPasses, resourceManagers, ecs, lightEntity);
			drawCSMShadows<AlphaTestComponent, DoubleSidedComponent>(renderPasses, resourceManagers, ecs, lightEntity);
			drawForwardPBR<OpaqueComponent, SingleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity);
			drawForwardPBR<OpaqueComponent, DoubleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity);
			drawForwardPBR<AlphaTestComponent, SingleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity);
			drawForwardPBR<AlphaTestComponent, DoubleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity);
			drawForwardPBR<TransparentComponent, SingleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity);
			drawForwardPBR<TransparentComponent, DoubleSidedComponent>(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity);
		}

		drawSkybox(renderPasses, sceneTargetHandle, viewport.mSize, cameraEntity);

		auto outputTargetHandle = resourceManagers.mFramebufferManager.asyncLoad(
			"Output Target",
			FramebufferExternalAttachments{
				FramebufferAttachment{outputColor},
			},
			resourceManagers.mTextureManager
		);
		renderPasses.clear(outputTargetHandle, types::framebuffer::AttachmentBit::Color, glm::vec4(0.f, 0.f, 0.f, 1.f), "Clear Output");
		const TextureHandle bloomResults = params.mDoBloom ? bloom(renderPasses, resourceManagers, viewport.mSize, sceneColor, params.mBloomParams) : sceneColor;
		drawFXAA(renderPasses, outputTargetHandle, viewport.mSize, tonemap(renderPasses, resourceManagers, viewport.mSize, bloomResults));
	}

	void Demo::imGuiEditor(ECS& ecs, ResourceManagers& resourceManagers) {
		if (auto paramsView = ecs.getComponent<GPUDrivenParamsComponent>()) {
			auto& params = std::get<1>(*paramsView);
			if (ImGui::Checkbox("GPU driven", &params.mGPUDriven)) {
				// The entities stay either way. Only the GPU copy of them comes and goes
				if (params.mGPUDriven) {
					_createScene(ecs, resourceManagers, *mScene);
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

			ImGui::Checkbox("Bloom", &params.mDoBloom);
			if (params.mDoBloom) {
				params.mBloomParams.imguiEditor();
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
