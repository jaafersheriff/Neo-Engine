#include "DrawLayout.hpp"

using namespace neo;

namespace GPUDriven {

	std::optional<uint32_t> DrawLayout::match(const ECS& ecs, ECS::Entity entity) const {
		std::optional<uint32_t> found;
		for (uint32_t i = 0; i < mNumBuckets; i++) {
			if (mMatchers[i](ecs, entity)) {
				if (found) {
					return std::nullopt;
				}
				found = i;
			}
		}
		return found;
	}

	CommandLayout DrawLayout::layOut(const PerBucket<uint32_t>& countPerBucket) const {
		CommandLayout layout;
		layout.mNumBuckets = mNumBuckets;
		for (uint32_t i = 0; i < mNumBuckets; i++) {
			layout.mKeys[i] = mKeys[i];
			layout.mRanges[i] = CommandRange{ layout.mNumCommands, countPerBucket[i] };
			layout.mNumCommands += countPerBucket[i];
		}
		return layout;
	}
}
