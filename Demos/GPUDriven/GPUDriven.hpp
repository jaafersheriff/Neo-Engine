#pragma once

#include "DemoInfra/IDemo.hpp"

#include "ECS/ECS.hpp"
#include "ResourceManager/FramebufferManager.hpp"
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

		void _initSharedGeometry(const ResourceManagers& resourceManagers);
		void _drawSharedGeometryPreview(RenderPasses& renderPasses, const FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const ECS::Entity cameraEntity) const;
		void _drawObjects(RenderPasses& renderPasses, const FramebufferHandle& outputTargetHandle, const glm::uvec2 viewport, const ECS::Entity cameraEntity) const;

		// Written in init, read only after that
		// TODO - these should live in a component
		MeshHandle mSharedMesh; // Every mesh, packed into one
		std::array<MeshRange, kNumMeshes> mMeshRanges;

		// One entry per object, same order in both
		std::vector<ObjectData> mObjects; // Uploaded to the GPU
		std::vector<uint32_t> mObjectMeshes; // Index into mMeshRanges. CPU only, it picks the draw arguments
	};
}
