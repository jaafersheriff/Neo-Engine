#pragma once

#include "DemoInfra/IDemo.hpp"

#include "ECS/ECS.hpp"
#include "ResourceManager/FramebufferManager.hpp"
#include "DrawCommand.hpp"
#include "ObjectData.hpp"
#include "PackedGeometry.hpp"

#include <array>
#include <vector>

using namespace neo;

namespace GPUDriven {

	class Demo : public IDemo {
	public:
		virtual IDemo::Config getConfig() const override;
		virtual void init(ECS& ecs, ResourceManagers& resourceManagers) override;
		virtual void render(RenderPasses& renderPasses, const ResourceManagers& resourceManagers, const ECS& ecs, const TextureHandle& outputColor, const TextureHandle& outputDepth) override;
		virtual void imGuiEditor(ECS& ecs, ResourceManagers& resourceManagers) override;

	private:
		static constexpr int kNumMeshes = 3;

		// Returns where each mesh landed in mSharedMesh
		std::array<MeshRange, kNumMeshes> _initSharedGeometry(const ResourceManagers& resourceManagers);
		void _drawObjects(RenderPasses& renderPasses, const FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const ECS::Entity cameraEntity) const;

		// Written in init, read only after that
		// TODO - these should live in a component
		MeshHandle mSharedMesh; // Every mesh, packed into one
		std::vector<ObjectData> mObjects;
		std::vector<DrawCommand> mCommands; // One per object
		uint32_t mNumPrimitives = 0; // Across every object, for the frame stats
	};
}
