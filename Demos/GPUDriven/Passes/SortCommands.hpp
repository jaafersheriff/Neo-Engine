#pragma once

#include "DrawCommands.hpp"
#include "GPUDriven/Scene/GPUScene.hpp"

#include "Renderer/RenderingSystems/RenderPass.hpp"

#include "Util/Assert.hpp"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>

namespace GPUDriven {

	// The most commands one bucket can hold and still be sorted. Must match the entries sortCommands.compute keeps in shared memory
	inline constexpr uint32_t kMaxSortedCommands = 2048;

	// Orders one bucket's visible commands far to near, by the view depth of each object's bounding sphere center, in sortCommands.compute
	void sortBucketCommands(neo::RenderPasses& renderPasses, const GPUSceneHandles& scene, const GPUDrawCommandHandles& drawCommands, uint32_t bucketIndex, const glm::vec3& camPos, const glm::vec3& camForward);

	// Orders the visible commands of the DrawLayout bucket declared with CompTs far to near, for blending 
	// drawCommands must be the view's that the bucket is drawn with. Must come after buildCommands and before drawObjects
	template<typename... CompTs>
	void sortCommands(neo::RenderPasses& renderPasses, const GPUSceneHandles& scene, const GPUDrawCommandHandles& drawCommands, const glm::vec3& camPos, const glm::vec3& camForward) {
		const std::optional<uint32_t> bucketIndex = scene.mObjects.mLayout.find<CompTs...>();
		NEO_ASSERT(bucketIndex, "No DrawLayout bucket was declared with these components");
		if (bucketIndex) {
			sortBucketCommands(renderPasses, scene, drawCommands, *bucketIndex, camPos, camForward);
		}
	}
}
