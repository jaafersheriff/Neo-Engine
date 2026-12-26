#pragma once

#include "ECS/ECS.hpp"
#include "ECS/Component/RenderingComponent/AlphaTestComponent.hpp"
#include "ECS/Component/RenderingComponent/OpaqueComponent.hpp"
#include "ECS/Component/RenderingComponent/TransparentComponent.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>

namespace GPUDriven {

	// Gives each pass component an index, so that GPU data can refer to a pass
	// TODO - belongs in the engine, once more than this demo needs it
	template<typename... PassComponentTs>
	struct PassList {
		static constexpr uint32_t kCount = sizeof...(PassComponentTs);

		// One T per pass, indexed by pass index
		template<typename T>
		using PerPass = std::array<T, kCount>;

		template<typename PassComponentT>
		[[nodiscard]] static constexpr uint32_t indexOf() {
			static_assert((std::is_same_v<PassComponentT, PassComponentTs> || ...), "Not a pass component");
			uint32_t index = 0;
			((std::is_same_v<PassComponentT, PassComponentTs> || (index++, false)) || ...);
			return index;
		}

		// The index of the first pass component that the entity has, or empty if the entity has none
		[[nodiscard]] static std::optional<uint32_t> findIndex(const neo::ECS& ecs, neo::ECS::Entity entity) {
			uint32_t index = 0;
			const bool found = ((ecs.has<PassComponentTs>(entity) || (index++, false)) || ...);
			return found ? std::optional<uint32_t>(index) : std::nullopt;
		}
	};

	// Every supported pass
	using PassTypes = PassList<neo::OpaqueComponent, neo::AlphaTestComponent, neo::TransparentComponent>;
}
