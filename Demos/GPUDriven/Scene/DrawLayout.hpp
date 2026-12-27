#pragma once

#include "ECS/ECS.hpp"
#include "Util/Assert.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace GPUDriven {

	// The most buckets a DrawLayout holds. Raise it to allow more. Every CommandLayout copy carries this many entries
	inline constexpr uint32_t kMaxBuckets = 16;

	// One T per bucket, indexed by bucket index
	template<typename T>
	using PerBucket = std::array<T, kMaxBuckets>;

	// The part of the command buffer that belongs to one bucket
	struct CommandRange {
		uint32_t mStartIndex = 0; // Index of the range's first DrawCommand in GPUDrawCommandHandles::mCommands
		uint32_t mCapacity = 0; // In DrawCommands. Room for every object in the bucket
	};

	namespace detail {
		// Only its address is used. Not const, so the linker can't fold the tags of different lists into one address
		template<typename... CompTs>
		inline char kBucketTag = 0;
	}

	// Names a bucket by its component list. The order counts: <A, B> and <B, A> are different buckets
	// TODO - get rid of that order limitation
	using BucketKey = const void*;
	template<typename... CompTs>
	[[nodiscard]] constexpr BucketKey bucketKeyOf() {
		return &detail::kBucketTag<CompTs...>;
	}

	// Where each bucket's commands sit in a view's command buffer. The same for every view
	// A plain copy, so it rides along on GPUSceneComponent
	struct CommandLayout {
		PerBucket<BucketKey> mKeys = {};
		PerBucket<CommandRange> mRanges = {};
		uint32_t mNumBuckets = 0;
		uint32_t mNumCommands = 0; // Sum of every range's capacity

		// Index of the bucket declared with exactly CompTs, in the same order. Empty if the DrawLayout never declared it
		template<typename... CompTs>
		[[nodiscard]] std::optional<uint32_t> find() const {
			for (uint32_t i = 0; i < mNumBuckets; i++) {
				if (mKeys[i] == bucketKeyOf<CompTs...>()) {
					return i;
				}
			}
			return std::nullopt;
		}
	};

	// Which objects share a command range, and so one multi-draw. The caller declares the buckets, extractObjects puts each object in one
	// Draws find their bucket again with the same component list, in the same order. Main thread only
	class DrawLayout {
	public:
		// A bucket for objects that have every one of CompTs
		template<typename... CompTs>
		void add() {
			NEO_ASSERT(mNumBuckets < kMaxBuckets, "DrawLayout is full, raise kMaxBuckets");
			if (mNumBuckets == kMaxBuckets) {
				return;
			}
			mKeys[mNumBuckets] = bucketKeyOf<CompTs...>();
			mMatchers[mNumBuckets] = [](const neo::ECS& ecs, neo::ECS::Entity entity) {
				return (ecs.has<CompTs>(entity) && ...);
			};
			mNumBuckets++;
		}

		// Index of the one bucket whose components the entity all has. Empty if it matches none, or more than one
		[[nodiscard]] std::optional<uint32_t> match(const neo::ECS& ecs, neo::ECS::Entity entity) const;

		// The ranges sit back to back in the order the buckets were added, with countPerBucket[i] commands of room for bucket i
		[[nodiscard]] CommandLayout layOut(const PerBucket<uint32_t>& countPerBucket) const;

	private:
		using Matcher = bool(*)(const neo::ECS&, neo::ECS::Entity);
		PerBucket<BucketKey> mKeys = {};
		PerBucket<Matcher> mMatchers = {};
		uint32_t mNumBuckets = 0;
	};
}
