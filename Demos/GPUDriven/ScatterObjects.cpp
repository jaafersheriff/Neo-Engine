#include "ScatterObjects.hpp"
#include "GPUSceneComponent.hpp"
#include "ObjectUpdate.hpp"

#include "ECS/ECS.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/ShaderBarrier.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

// TEMPORARY - raw GL for the upload, see below
#include <GL/glew.h>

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
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mUpdateBuffer)) {
				return;
			}
			// Resolved even when nothing moved, because buffers that go unused for a few frames are evicted
			const ShaderBuffer& objectBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mObjects);
			const ShaderBuffer& updateBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mUpdateBuffer);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle) || !scene.mUpdates || scene.mUpdates->empty()) {
				return;
			}
			const uint32_t numUpdates = static_cast<uint32_t>(scene.mUpdates->size());
			const uint32_t byteSize = numUpdates * static_cast<uint32_t>(sizeof(ObjectUpdate));
			NEO_ASSERT(byteSize <= updateBuffer.mByteSize, "More updates than objects");

			// Raw GL instead of transact(), because this frame's matrices have to land with this frame's camera
			// The main thread runs ahead of the render thread, so a transaction could be applied a frame early
			glNamedBufferSubData(updateBuffer.mBufferID, 0, byteSize, scene.mUpdates->data());

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			shader.bindUniform("numUpdates", numUpdates);
			auto updateBarrier = shader.bindShaderBuffer("Updates", updateBuffer, types::shader::Access::Read);
			auto objectBarrier = shader.bindShaderBuffer("Objects", objectBuffer, types::shader::Access::Write);
			shader.dispatch({ std::ceil(numUpdates / kGroupSize), 1, 1 });

		}, "Scatter Objects");
	}
}
