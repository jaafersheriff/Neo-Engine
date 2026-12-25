#include "BuildCommands.hpp"
#include "GPUSceneComponent.hpp"

#include "ECS/ECS.hpp"

#include "GLBackend/ResolvedShaderInstance.hpp"
#include "GLBackend/ShaderBarrier.hpp"
#include "GLBackend/SourceShader.hpp"

#include "HAL/GpuScope.hpp"

using namespace neo;

namespace GPUDriven {

	namespace {
		constexpr uint32_t kGroupSize = 64; // Must match local_size_x in buildCommands.compute
	}

	void buildCommands(RenderPasses& renderPasses) {
		renderPasses.computePass([](const ResourceManagers& resourceManagers, const ECS& ecs) {
			TRACY_GPUN("Build Commands");
			const auto sceneView = ecs.cGetComponent<GPUSceneComponent>();
			if (!sceneView) {
				return;
			}
			const auto& scene = std::get<1>(*sceneView);

			auto shaderHandle = resourceManagers.mShaderManager.asyncLoad("Build Commands Shader", ShaderBuilder{}
				.setStage(types::shader::Stage::Compute, "gpudriven/buildCommands.compute")
			);

			if (!resourceManagers.mShaderBufferManager.isValid(scene.mObjects)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mMeshRanges)
				|| !resourceManagers.mShaderBufferManager.isValid(scene.mCommands)) {
				return;
			}
			// Resolve these even if the shader isn't ready, because buffers that go unused for a few frames are evicted
			const ShaderBuffer& objectBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mObjects);
			const ShaderBuffer& meshRangeBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mMeshRanges);
			const ShaderBuffer& commandBuffer = resourceManagers.mShaderBufferManager.resolve(scene.mCommands);

			if (!resourceManagers.mShaderManager.isValid(shaderHandle)) {
				return;
			}

			auto& shader = resourceManagers.mShaderManager.resolveDefines(shaderHandle, {});
			shader.bind();

			shader.bindUniform("numObjects", scene.mNumCommands); // TODO - rename mNumCommands to mNumObjects.. or extract info that from ECS

			auto objectBarrier = shader.bindShaderBuffer("Objects", objectBuffer, types::shader::Access::Read);
			auto meshRangeBarrier = shader.bindShaderBuffer("MeshRanges", meshRangeBuffer, types::shader::Access::Read);
			auto commandBarrier = shader.bindShaderBuffer("Commands", commandBuffer, types::shader::Access::Write);

			shader.dispatch({ (scene.mNumCommands + kGroupSize - 1) / kGroupSize, 1, 1 }); // Rounded up
			
		}, "Build Commands");
	}
}
