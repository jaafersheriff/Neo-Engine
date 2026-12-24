#include "GPUDriven.hpp"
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

#include "Util/HashedString.hpp"

using namespace neo;

/* Game object definitions */

namespace GPUDriven {

	namespace {
		constexpr int[2] kGridSize = {20, 5}; // Objects per axis, so 10,000 total
		constexpr float kGridSpacing = 3.f;
	}

	IDemo::Config Demo::getConfig() const {
		IDemo::Config config;
		config.name = "GPU Driven";
		return config;
	}

	void Demo::init(ECS& ecs, ResourceManagers& resourceManagers) {
		NEO_UNUSED(resourceManagers);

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
		const MeshHandle meshes[] = {
			HashedString("cube"),
			HashedString("sphere"),
			HashedString("icosahedron"),
		};
		constexpr float kGridCenter = (kGridSize - 1) / 2.f;
		for (int z = 0; z < kGridSize; z++) {
			for (int y = 0; y < kGridSize; y++) {
				for (int x = 0; x < kGridSize; x++) {
					const glm::vec3 cell(x, y, z);

					MaterialComponent material;
					material.mAlbedoColor = glm::vec4(0.2f + 0.8f * cell / static_cast<float>(kGridSize - 1), 1.f);
					ecs.submitEntity(std::move(ECS::EntityBuilder{}
						.attachComponent<SpatialComponent>((cell - kGridCenter) * kGridSpacing)
						.attachComponent<MeshComponent>(meshes[(x + y + z) % 3])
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
		drawPhong<OpaqueComponent>(renderPasses, outputTargetHandle, viewport.mSize, cameraEntity);
	}

}
