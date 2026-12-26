#pragma once

#include "Scene/GPUScene.hpp"

#include "DemoInfra/IDemo.hpp"

#include "ECS/ECS.hpp"
#include "ResourceManager/FramebufferManager.hpp"

#include <memory>

using namespace neo;

namespace GPUDriven {

	class Demo : public IDemo {
	public:
		virtual IDemo::Config getConfig() const override;
		virtual void init(ECS& ecs, ResourceManagers& resourceManagers) override;
		virtual void render(RenderPasses& renderPasses, const ResourceManagers& resourceManagers, const ECS& ecs, const TextureHandle& outputColor, const TextureHandle& outputDepth) override;
		virtual void imGuiEditor(ECS& ecs, ResourceManagers& resourceManagers) override;
		virtual void destroy() override;

	private:
		// Main thread only, so render must not use this. Lives from init to destroy
		// Loading jobs can hold a reference to it, because the engine waits for them before it calls destroy
		std::unique_ptr<GPUScene> mScene;
	};
}
