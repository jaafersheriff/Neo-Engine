#include "ScatterObjects.hpp"
#include "GPUSceneComponent.hpp"

#include "ECS/ECS.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/ShaderBarrier.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

using namespace neo;

namespace GPUDriven {

	namespace {
		constexpr uint32_t kGroupSize = 64; // Must match local_size_x in scatter.compute
	}

	void scatterObjects(RenderPasses& renderPasses) {
		renderPasses.computePass([](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Scatter Objects");
			const auto sceneView = ecs.cGetComponent<GPUSceneComponent>();
			if (!sceneView) {
				return;
			}
			const auto& scene = std::get<1>(*sceneView);

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Scatter Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Compute, "gpudriven/scatter.compute")
			);

			if (!resourceManagers.mShaderBufferManager.isValid(scene.mObjects)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mUpdates)) {
				return;
			}
			// Resolve both even when nothing moved, because buffers that go unused for a few frames are evicted
			const ShaderBuffer& objectBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mObjects);
			const ShaderBuffer& updateBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mUpdates);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle) || scene.mNumUpdates == 0) {
				return;
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			shader.bindUniform("numUpdates", scene.mNumUpdates);
			auto updateBarrier = shader.bindShaderBuffer("Updates", updateBuffer, types::shader::Access::Read);
			auto objectBarrier = shader.bindShaderBuffer("Objects", objectBuffer, types::shader::Access::Write);
			shader.dispatch({ (scene.mNumUpdates + kGroupSize - 1) / kGroupSize, 1, 1 }); // Rounded up
		}, "Scatter Objects");
	}
}
