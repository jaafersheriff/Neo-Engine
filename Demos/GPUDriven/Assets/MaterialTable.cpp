#include "MaterialTable.hpp"

#include "Util/HashedString.hpp"

using namespace neo;

namespace GPUDriven {

	uint32_t MaterialTable::findOrAdd(const MaterialData& material) {
		for (size_t i = 0; i < mMaterials.size(); i++) {
			if (mMaterials[i] == material) {
				return static_cast<uint32_t>(i);
			}
		}

		mMaterials.push_back(material);
		return static_cast<uint32_t>(mMaterials.size() - 1);
	}

	const GPUMaterialsHandles& MaterialTable::upload(const ResourceManagers& resourceManagers) {
		mHandles.mNumMaterials = static_cast<uint32_t>(mMaterials.size());
		mHandles.mMaterialsHandle = resourceManagers.mShaderBufferManager.asyncLoad(HashedString("Materials"), ShaderBufferLoadDetails{
			static_cast<uint32_t>(mMaterials.size() * sizeof(MaterialData)),
			reinterpret_cast<const uint8_t*>(mMaterials.data()),
			false
		});
		return mHandles;
	}

	void MaterialTable::discard(const ResourceManagers& resourceManagers) {
		resourceManagers.mShaderBufferManager.discard(mHandles.mMaterialsHandle);
		mHandles = {};
		mMaterials.clear();
	}
}
