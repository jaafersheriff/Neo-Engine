#include "Base/BaseDemo.hpp"
#include "Compute/Compute.hpp"
 #include "CSM/CSM.hpp"
 #include "Cornell/Cornell.hpp"
 #include "DrawStress/DrawStress.hpp"
 #include "Fireworks/FireworkDemo.hpp"
 #include "GPUDriven/GPUDriven.hpp"
 #include "NormalVisualizer/NormalVisualizer.hpp"
 #include "DeferredPBR/DeferredPBR.hpp"

#include <vector>
#include <memory>

static int sCurrentDemo = 0;
static std::vector<neo::IDemo*> sDemos = {
	new GPUDriven::Demo(),
	new Base::Demo(),
	new CSM::Demo(),
	new DeferredPBR::Demo(),
	new Compute::Demo(),
	new Fireworks::Demo(),
	new Cornell::Demo(),
	new DrawStress::Demo(),
	new NormalVisualizer::Demo(),
};

