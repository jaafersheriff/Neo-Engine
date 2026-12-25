#include "ScatterObjects.hpp"
#include "GPUObjects.hpp"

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
			const auto objectsView = ecs.cGetComponent<GPUObjectsComponent>();
			if (!objectsView) {
				return;
			}
			const auto& objects = std::get<1>(*objectsView);

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Scatter Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Compute, "gpudriven/scatter.compute")
			);

			if (!resourceManagers.mShaderBufferManager.isValid(objects.mObjects)
				|| !resourceManagers.mShaderBufferManager.isValid(objects.mUpdates)) {
				return;
			}
			// Resolve both even when nothing moved, because buffers that go unused for a few frames are evicted
			const ShaderBuffer& objectBuffer = resourceManagers.mShaderBufferManager.resolve(objects.mObjects);
			const ShaderBuffer& updateBuffer = resourceManagers.mShaderBufferManager.resolve(objects.mUpdates);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle) || objects.mNumUpdates == 0) {
				return;
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			shader.bindUniform("numUpdates", objects.mNumUpdates);
			auto updateBarrier = shader.bindShaderBuffer("Updates", updateBuffer, types::shader::Access::Read);
			auto objectBarrier = shader.bindShaderBuffer("Objects", objectBuffer, types::shader::Access::Write);
			shader.dispatch({ (objects.mNumUpdates + kGroupSize - 1) / kGroupSize, 1, 1 }); // Rounded up
		}, "Scatter Objects");
	}
}
