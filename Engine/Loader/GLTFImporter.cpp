#include "GLTFImporter.hpp"

#include "GLBackend/Mesh.hpp"
#include "GLBackend/Texture.hpp"

#include "ECS/ECS.hpp"
#include "ECS/Component/EngineComponents/TagComponent.hpp"

#include "ResourceManager/ResourceManagers.hpp"

#include "Jobs/JobSystem.hpp"
#include "Loader/STBIImageData.hpp"
#include "Util/ServiceLocator.hpp"

#include <filesystem>

#pragma warning(push)
#pragma warning(disable: 4201)
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable: 4018)
#pragma warning(disable: 4100)
#pragma warning(disable: 4267)
#define TINYGLTF_USE_CPP14 
#include <tiny_gltf.h>
#pragma warning(pop)

namespace {
	inline neo::types::mesh::Primitive _translateTinyGltfPrimitiveType(int mode) {
		switch (mode) {
		case TINYGLTF_MODE_POINTS:
			return neo::types::mesh::Primitive::Points;
			break;
		case TINYGLTF_MODE_LINE:
			return neo::types::mesh::Primitive::Line;
			break;
		case TINYGLTF_MODE_LINE_LOOP:
			return neo::types::mesh::Primitive::LineLoop;
			break;
		case TINYGLTF_MODE_LINE_STRIP:
			return neo::types::mesh::Primitive::LineStrip;
			break;
		case TINYGLTF_MODE_TRIANGLES:
			return neo::types::mesh::Primitive::Triangles;
			break;
		case TINYGLTF_MODE_TRIANGLE_STRIP:
			return neo::types::mesh::Primitive::TriangleStrip;
			break;
		case TINYGLTF_MODE_TRIANGLE_FAN:
			return neo::types::mesh::Primitive::TriangleFan;
			break;
		default:
			NEO_FAIL("Invalid primitive type: %d", mode);
			return neo::types::mesh::Primitive::TriangleStrip;
		}
	}

	inline neo::types::ByteFormats _translateTinyGltfComponentType(int tinyGltfComponentType) {
		switch (tinyGltfComponentType) {
		case TINYGLTF_COMPONENT_TYPE_BYTE:
			return neo::types::ByteFormats::Byte;
		case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
			return neo::types::ByteFormats::UnsignedByte;
		case TINYGLTF_COMPONENT_TYPE_SHORT:
			return neo::types::ByteFormats::Short;
		case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
			return neo::types::ByteFormats::UnsignedShort;
		case TINYGLTF_COMPONENT_TYPE_INT:
			return neo::types::ByteFormats::Int;
		case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
			return neo::types::ByteFormats::UnsignedInt;
		case TINYGLTF_COMPONENT_TYPE_DOUBLE:
			return neo::types::ByteFormats::Double;
		case TINYGLTF_COMPONENT_TYPE_FLOAT:
			return neo::types::ByteFormats::Float;
		default:
			NEO_FAIL("Invalid component type: %d", tinyGltfComponentType);
			return neo::types::ByteFormats::Float;
		}
	}

	// Images always decode to RGBA, as tinygltf's own loader did, so the texel size only comes from the bit depth
	inline neo::types::InternalFormats _rgbaInternalFormat(neo::types::ByteFormats byteFormat) {
		switch (byteFormat) {
		case neo::types::ByteFormats::UnsignedByte:
			return neo::types::InternalFormats::RGBA8_UNORM;
		case neo::types::ByteFormats::UnsignedShort:
			return neo::types::InternalFormats::RGBA16_UI;
		default:
			NEO_FAIL("Unsupported image byte format");
			return neo::types::InternalFormats::RGBA8_UNORM;
		}
	}

	inline neo::types::texture::Filters _translateTinyGltfFilter(int filter, bool useMip) {
		switch (filter) {
		case TINYGLTF_TEXTURE_FILTER_NEAREST:
			return neo::types::texture::Filters::Nearest;
			break;
		case TINYGLTF_TEXTURE_FILTER_LINEAR:
			return neo::types::texture::Filters::Linear;
			break;
		case TINYGLTF_TEXTURE_FILTER_NEAREST_MIPMAP_NEAREST:
			if (useMip) {
				return neo::types::texture::Filters::Nearest;
			}
			else {
				return neo::types::texture::Filters::Nearest;
			}
			break;
		case TINYGLTF_TEXTURE_FILTER_LINEAR_MIPMAP_NEAREST:
			if (useMip) {
				return neo::types::texture::Filters::Nearest;
			}
			else {
				return neo::types::texture::Filters::Linear;
			}
			break;
		case TINYGLTF_TEXTURE_FILTER_NEAREST_MIPMAP_LINEAR:
			if (useMip) {
				return neo::types::texture::Filters::Linear;
			}
			else {
				return neo::types::texture::Filters::Nearest;
			}
			break;
		case TINYGLTF_TEXTURE_FILTER_LINEAR_MIPMAP_LINEAR:
			if (useMip) {
				return neo::types::texture::Filters::Linear;
			}
			else {
				return neo::types::texture::Filters::Linear;
			}
			break;
		default:
			NEO_FAIL("Unsupported texture filter");
			return neo::types::texture::Filters::Linear;
			break;
		}
	}

	inline neo::types::texture::Wraps _translateTinyGltfWrap(int wrap) {
		switch (wrap) {
		case TINYGLTF_TEXTURE_WRAP_REPEAT:
			return neo::types::texture::Wraps::Repeat;
			break;
		case TINYGLTF_TEXTURE_WRAP_CLAMP_TO_EDGE:
			return neo::types::texture::Wraps::Clamp;
			break;
		case TINYGLTF_TEXTURE_WRAP_MIRRORED_REPEAT:
			return neo::types::texture::Wraps::Mirrored;
			break;
		default:
			NEO_FAIL("Unsupported texture wrap");
			return neo::types::texture::Wraps::Clamp;
			break;
		}
	}

	// One per model.images entry. Null if it didn't decode
	using DecodedImages = std::vector<std::unique_ptr<neo::STBImageData>>;

	// Reads and decodes every image wide. baseDir is the glTF's directory, which external image uris are relative to
	DecodedImages _decodeImages(tinygltf::Model& model, const std::filesystem::path& baseDir) {
		using namespace neo;
		TRACY_ZONE();

		DecodedImages decoded(model.images.size());
		ServiceLocator<JobSystem>::ref().parallelFor(static_cast<uint32_t>(model.images.size()), 1, [&](uint32_t begin, uint32_t end, uint32_t) {
			for (uint32_t i = begin; i < end; ++i) {
				TRACY_ZONEN("Decode Image");
				tinygltf::Image& image = model.images[i];

				// No flip, glTF's UV origin is the top left
				if (image.bufferView > -1) {
					const tinygltf::BufferView& bufferView = model.bufferViews[image.bufferView];
					decoded[i] = std::make_unique<STBImageData>(model.buffers[bufferView.buffer].data.data() + bufferView.byteOffset, bufferView.byteLength, types::texture::BaseFormats::RGBA, false);
				}
				else if (!image.image.empty()) {
					// Data uri
					decoded[i] = std::make_unique<STBImageData>(image.image.data(), image.image.size(), types::texture::BaseFormats::RGBA, false);
					std::vector<unsigned char>().swap(image.image); // Clear tinygltf's copy now that we have our own
				}
				else if (!image.uri.empty()) {
					// External file. TINYGLTF_NO_EXTERNAL_IMAGE leaves only its uri
					std::string filePath;
					tinygltf::URIDecode(image.uri, &filePath, nullptr);
					const std::string fullPath = (baseDir / std::filesystem::u8path(filePath)).u8string();
					decoded[i] = std::make_unique<STBImageData>(fullPath.c_str(), types::texture::BaseFormats::RGBA, false);
				}
				else {
					NEO_LOG_E("Image %u has no data", i);
				}
			}
		}, JobPriority::Low);
		return decoded;
	}

	neo::TextureHandle _loadTexture(neo::TextureManager& textureManager, const char* path, const tinygltf::Model& model, const DecodedImages& images, int index, int texCoord) {
		using namespace neo; 
		TRACY_ZONE();

		if (index == -1) {
			return NEO_INVALID_HANDLE;
		}
		if (texCoord > 0) {
			NEO_FAIL("Texture wants to use a different texcoord? This probably won't work");
		}

		const auto& texture = model.textures[index];
		const auto& image = model.images[texture.source];

		std::string handleName = !image.uri.empty()
			? image.uri
			: (std::string(path) + "_Image" + std::to_string(texture.source) + "_Texture" + std::to_string(index));

		TextureHandle textureHandle = HashedString(handleName.c_str());
		if (!texture.name.empty()) {
			NEO_LOG_V("Processing texture %s", texture.name.c_str());
		}
		else {
			NEO_LOG_V("Processing texture %s", handleName.c_str());
		}

		if (textureManager.isValid(textureHandle) || textureManager.isQueued(textureHandle)) {
			NEO_LOG_V("Texture %s is already loaded -- skipping", image.uri.c_str());
			return textureHandle;
		}

		const STBImageData* decodedImage = images[texture.source].get();
		if (!decodedImage || !*decodedImage) {
			NEO_LOG_E("Image %d of %s didn't decode -- %s gets no texture", texture.source, path, handleName.c_str());
			return NEO_INVALID_HANDLE;
		}

		TextureBuilder builder;
		builder.mFormat.mType = decodedImage->mByteFormat;
		builder.mFormat.mInternalFormat = _rgbaInternalFormat(decodedImage->mByteFormat);
		builder.mFormat.mMipCount = 6; // Don't want to risk blowing up vram?
		if (texture.sampler > -1) {
			const auto& sampler = model.samplers[texture.sampler];
			if (sampler.minFilter > -1) {
				builder.mFormat.mFilter.mMin = _translateTinyGltfFilter(sampler.minFilter, false);
				builder.mFormat.mFilter.mMip = _translateTinyGltfFilter(sampler.minFilter, true);
			}
			if (sampler.magFilter > -1) {
				builder.mFormat.mFilter.mMag = _translateTinyGltfFilter(sampler.magFilter, false);
			}
			if (sampler.wrapS > -1) {
				builder.mFormat.mWrap.mS = _translateTinyGltfWrap(sampler.wrapS);
			}
			if (sampler.wrapT > -1) {
				builder.mFormat.mWrap.mT = builder.mFormat.mWrap.mR = _translateTinyGltfWrap(sampler.wrapT);
			}
		}

		builder.mDimensions.x = static_cast<uint16_t>(decodedImage->mWidth);
		builder.mDimensions.y = static_cast<uint16_t>(decodedImage->mHeight);
		builder.mData = decodedImage->mData;
		return textureManager.asyncLoad(textureHandle, builder, !texture.name.empty() ? texture.name : handleName);
	}

	neo::SpatialComponent _processSpatial(const tinygltf::Node& node, glm::mat4 parentXform) {
		using namespace neo;
		TRACY_ZONE();

		// Spatial
		SpatialComponent nodeSpatial;
		glm::mat4 localTransform(1.f);
		if (node.matrix.size() == 16) {
			localTransform = glm::mat4(glm::make_mat4(node.matrix.data()));
		}
		else {
			if (node.translation.size() == 3) {
				nodeSpatial.setPosition(glm::vec3(node.translation[0], node.translation[1], node.translation[2]));
			}
			if (node.scale.size() == 3) {
				nodeSpatial.setScale(glm::vec3(node.scale[0], node.scale[1], node.scale[2]));
			}
			if (node.rotation.size() == 4) {
				glm::quat q = glm::make_quat(node.rotation.data());
				nodeSpatial.setOrientation(glm::mat3_cast(q));
			}
			localTransform = nodeSpatial.getModelMatrix();
		}
		nodeSpatial.setModelMatrix(parentXform * localTransform);

		return nodeSpatial;
	}

	neo::GLTFImporter::CameraNode _processCameraNode(const tinygltf::Model& model, const tinygltf::Node& node, const neo::SpatialComponent& nodeSpatial) {
		using namespace neo;
		TRACY_ZONE();

		std::optional<CameraComponent> camera;
		const auto& gltfCamera = model.cameras[node.camera];
		if (gltfCamera.type == "perspective") {
			camera = CameraComponent(
				static_cast<float>(gltfCamera.perspective.znear), static_cast<float>(gltfCamera.perspective.zfar),
				CameraComponent::Perspective {
					static_cast<float>(glm::degrees(gltfCamera.perspective.yfov)),
					static_cast<float>(gltfCamera.perspective.aspectRatio)
				}
			);
		}
		else {
			camera = CameraComponent(
				static_cast<float>(gltfCamera.perspective.znear), static_cast<float>(gltfCamera.perspective.zfar),
				CameraComponent::Orthographic {
					glm::vec2(gltfCamera.orthographic.xmag / -2.f, gltfCamera.orthographic.xmag / 2.f),
					glm::vec2(gltfCamera.orthographic.ymag / -2.f, gltfCamera.orthographic.ymag / 2.f)
				}
			);
		}

		return GLTFImporter::CameraNode{
			gltfCamera.name,
			nodeSpatial,
			*camera
		};
	}

	std::vector<neo::GLTFImporter::MeshNode> _processMeshNode(const char* path, neo::ResourceManagers& resourceManagers, const tinygltf::Model& model, const DecodedImages& images, const tinygltf::Node& node, const neo::SpatialComponent& nodeSpatial) {
		using namespace neo;
		TRACY_ZONE();

		std::vector<neo::GLTFImporter::MeshNode> outNodes;
		// Mesh
		if (!model.meshes[node.mesh].name.empty()) {
			NEO_LOG_V("Processing mesh %s", model.meshes[node.mesh].name.c_str());
		}
		for (int i = 0; i < model.meshes[node.mesh].primitives.size(); i++) {
			const auto& gltfMesh = model.meshes[node.mesh].primitives[i];

			GLTFImporter::MeshNode outNode;
			outNode.mName = node.name + std::to_string(i);
			outNode.mSpatial = nodeSpatial;

			MeshLoadDetails builder;
			builder.mPrimtive = _translateTinyGltfPrimitiveType(gltfMesh.mode);

			// Indices
			if (gltfMesh.indices > -1)
			{
				auto& accessor = model.accessors[gltfMesh.indices];
				NEO_ASSERT(!accessor.sparse.isSparse, "Sparse accessor unsupported");

				auto& bufferView = model.bufferViews[accessor.bufferView];
				NEO_ASSERT(bufferView.target == TINYGLTF_TARGET_ELEMENT_ARRAY_BUFFER, "Indices bufferview isn't an index buffer?");

				const auto& buffer = model.buffers[bufferView.buffer];

				builder.mElementBuffer = {
					static_cast<uint32_t>(accessor.count),
					_translateTinyGltfComponentType(accessor.componentType),
					// Only this accessor's indices. Many meshes can share one buffer view
					static_cast<uint32_t>(accessor.count * tinygltf::GetComponentSizeInBytes(accessor.componentType)),
					static_cast<const uint8_t*>(buffer.data.data()) + bufferView.byteOffset + accessor.byteOffset
				};
			}

			for (const auto& attribute : gltfMesh.attributes) {
				const auto& accessor = model.accessors[attribute.second];
				NEO_ASSERT(!accessor.sparse.isSparse, "Sparse accessor unsupported");

				types::mesh::VertexType vertexType = types::mesh::VertexType::Position;
				if (attribute.first == "POSITION") {
					if (accessor.maxValues.size() == 3) {
						outNode.mMax = glm::vec3(accessor.maxValues[0], accessor.maxValues[1], accessor.maxValues[2]);
					}
					if (accessor.minValues.size() == 3) {
						outNode.mMin = glm::vec3(accessor.minValues[0], accessor.minValues[1], accessor.minValues[2]);
					}
				}
				else if (attribute.first == "NORMAL") {
					vertexType = types::mesh::VertexType::Normal;
				}
				else if (attribute.first == "TEXCOORD_0") {
					vertexType = types::mesh::VertexType::Texture0;
				}
				else if (attribute.first == "TANGENT") {
					vertexType = types::mesh::VertexType::Tangent;
				}
				else {
					NEO_FAIL("TODO: unsupported attribute: %s", attribute.first.c_str());
					continue;
				}

				const auto& bufferView = model.bufferViews[accessor.bufferView];
				const auto& buffer = model.buffers[bufferView.buffer];

				// Only this accessor's vertices, from its first byte to its last. Many meshes can share one buffer view
				const uint32_t components = static_cast<uint32_t>(tinygltf::GetNumComponentsInType(accessor.type));
				const uint32_t vertexSize = components * static_cast<uint32_t>(tinygltf::GetComponentSizeInBytes(accessor.componentType));
				const uint32_t stride = static_cast<uint32_t>(accessor.ByteStride(bufferView));
				const uint32_t vertexCount = static_cast<uint32_t>(accessor.count);

				// TODO : this is duplicating vertex data when attributes are interleaved. Would be better to split glBufferData from glVertexAttribPointer
				builder.mVertexBuffers[vertexType] = {
					components,
					stride,
					_translateTinyGltfComponentType(accessor.componentType),
					accessor.normalized,
					vertexCount * components, // In components, not vertices, same as MeshGenerator
					0,
					(vertexCount - 1) * stride + vertexSize,
					static_cast<const uint8_t*>(buffer.data.data()) + bufferView.byteOffset + accessor.byteOffset
				};
			}

			// Keyed on indices, because glTF names don't have to be unique. Nodes that share a mesh share the handle
			const std::string key = std::string(path) + "_Mesh" + std::to_string(node.mesh) + "_Primitive" + std::to_string(i);
			const std::string& meshName = model.meshes[node.mesh].name;
			const std::string debugName = meshName.empty() ? key : meshName + " (" + key + ")";
			NEO_LOG_I("Loaded mesh %s", debugName.c_str());
			outNode.mMeshHandle = resourceManagers.mMeshManager.asyncLoad(MeshHandle(HashedString(key.c_str())), builder, debugName);
			outNode.mMeshDetails = builder;

			if (gltfMesh.material > -1) {
				auto& material = model.materials[gltfMesh.material];

				if (!material.lods.empty()) {
					NEO_FAIL("Material %s has LODs -- unsupported", material.name.c_str());
				}
				if (material.alphaCutoff != 0.5) {
					NEO_FAIL("Material %s has nonstandard alpha cutoff: %0.2f -- unsupported", material.name.c_str(), material.alphaCutoff);
				}

				outNode.mDoubleSided = material.doubleSided;

				if (material.alphaMode == "OPAQUE") {
					outNode.mAlphaMode = GLTFImporter::MeshNode::AlphaMode::Opaque;
				}
				else if (material.alphaMode == "MASK") {
					outNode.mAlphaMode = GLTFImporter::MeshNode::AlphaMode::AlphaTest;
				}
				else if (material.alphaMode == "BLEND") {
					outNode.mAlphaMode = GLTFImporter::MeshNode::AlphaMode::Transparent;
				}
				else {
					NEO_FAIL("Invalid alpha mode");
				}

				outNode.mMaterial.mNormalMap = _loadTexture(resourceManagers.mTextureManager, path, model, images, material.normalTexture.index, material.normalTexture.texCoord);
				outNode.mMaterial.mNormalScale = static_cast<float>(material.normalTexture.scale);

				outNode.mMaterial.mOcclusionMap = _loadTexture(resourceManagers.mTextureManager, path, model, images, material.occlusionTexture.index, material.occlusionTexture.texCoord);
				outNode.mMaterial.mOcclusionStrength = static_cast<float>(material.occlusionTexture.strength);

				if (material.emissiveFactor.size() == 3) {
					outNode.mMaterial.mEmissiveFactor = glm::vec3(material.emissiveFactor[0], material.emissiveFactor[1], material.emissiveFactor[2]);
				}
				// KHR_materials_emissive_strength scales emissiveFactor past the core spec's [0, 1]
				if (auto strength = material.extensions.find("KHR_materials_emissive_strength"); strength != material.extensions.end()) {
					const tinygltf::Value& emissiveStrength = strength->second.Get("emissiveStrength");
					if (emissiveStrength.IsNumber()) {
						outNode.mMaterial.mEmissiveFactor *= static_cast<float>(emissiveStrength.GetNumberAsDouble());
					}
				}
				outNode.mMaterial.mEmissiveMap = _loadTexture(resourceManagers.mTextureManager, path, model, images, material.emissiveTexture.index, material.emissiveTexture.texCoord);

				outNode.mMaterial.mMetallic = static_cast<float>(material.pbrMetallicRoughness.metallicFactor);
				outNode.mMaterial.mRoughness = static_cast<float>(material.pbrMetallicRoughness.roughnessFactor);
				if (material.pbrMetallicRoughness.baseColorFactor.size() == 4) {
					outNode.mMaterial.mAlbedoColor = glm::vec4(
						material.pbrMetallicRoughness.baseColorFactor[0],
						material.pbrMetallicRoughness.baseColorFactor[1],
						material.pbrMetallicRoughness.baseColorFactor[2],
						material.pbrMetallicRoughness.baseColorFactor[3]
					);
				}
				outNode.mMaterial.mAlbedoMap = _loadTexture(resourceManagers.mTextureManager, path, model, images, material.pbrMetallicRoughness.baseColorTexture.index, material.pbrMetallicRoughness.baseColorTexture.texCoord);
				outNode.mMaterial.mMetallicRoughnessMap = _loadTexture(resourceManagers.mTextureManager, path, model, images, material.pbrMetallicRoughness.metallicRoughnessTexture.index, material.pbrMetallicRoughness.metallicRoughnessTexture.texCoord);

			}
			outNodes.emplace_back(outNode);
		}

		return outNodes;
	}

	void _processNode(
		const char* path,
		const int nodeID,
		neo::ResourceManagers& resourceManagers,
		const tinygltf::Model& model,
		const DecodedImages& images,
		const tinygltf::Node& node,
		glm::mat4 parentXform,
		neo::ECS& ecs,
		neo::GLTFImporter::MeshNodeOp meshNodeOperator,
		neo::GLTFImporter::CameraNodeOp cameraNodeOperator
	);

	constexpr uint32_t kNodeGoWideThreshold = 8;

	// Processes a list of sibling nodes, wide when the list is >= kNodeGoWideThreshold
	void _processNodes(
		const char* path,
		const std::vector<int>& nodeIDs,
		neo::ResourceManagers& resourceManagers,
		const tinygltf::Model& model,
		const DecodedImages& images,
		glm::mat4 parentXform,
		neo::ECS& ecs,
		neo::GLTFImporter::MeshNodeOp meshNodeOperator,
		neo::GLTFImporter::CameraNodeOp cameraNodeOperator
	) {
		const uint32_t count = static_cast<uint32_t>(nodeIDs.size());
		if (count < kNodeGoWideThreshold) {
			for (int nodeID : nodeIDs) {
				_processNode(path, nodeID, resourceManagers, model, images, model.nodes[nodeID], parentXform, ecs, meshNodeOperator, cameraNodeOperator);
			}
			return;
		}

		neo::ServiceLocator<neo::JobSystem>::ref().parallelFor(count, 1, [&](uint32_t begin, uint32_t end, uint32_t) {
			for (uint32_t i = begin; i < end; ++i) {
				const int nodeID = nodeIDs[i];
				_processNode(path, nodeID, resourceManagers, model, images, model.nodes[nodeID], parentXform, ecs, meshNodeOperator, cameraNodeOperator);
			}
		}, neo::JobPriority::Low);
	}

	void _processNode(
		const char* path, 
		const int nodeID, 
		neo::ResourceManagers& resourceManagers, 
		const tinygltf::Model& model,
		const DecodedImages& images,
		const tinygltf::Node& node, 
		glm::mat4 parentXform,
		neo::ECS& ecs,
		neo::GLTFImporter::MeshNodeOp meshNodeOperator,
		neo::GLTFImporter::CameraNodeOp cameraNodeOperator
	) {

		using namespace neo;
		TRACY_ZONE();
		if (!node.name.empty()) {
			NEO_LOG_V("Processing node %s", node.name.c_str());
		}
		else {
			NEO_LOG_V("Processing node %d", nodeID);
		}

		SpatialComponent nodeSpatial = _processSpatial(node, parentXform);
		const glm::mat4 childXform = nodeSpatial.getModelMatrix();
		_processNodes(path, node.children, resourceManagers, model, images, childXform, ecs, meshNodeOperator, cameraNodeOperator);

		if (node.camera > -1) {
			TRACY_ZONEN("CameraNodeOp");
			cameraNodeOperator(ecs, _processCameraNode(model, node, nodeSpatial));
		}
		else if (node.mesh > -1) {
			for (const GLTFImporter::MeshNode& mesh : _processMeshNode(path, resourceManagers, model, images, node, nodeSpatial)) {
				TRACY_ZONEN("MeshNodeOp");
				meshNodeOperator(ecs, mesh);
			}
		}
		if (node.light > -1) {
			auto& light = model.lights[node.light];
			if (!light.extensions.empty()) {
				NEO_FAIL("Light with extensions");
			}
		}
	}
}

namespace neo {
	namespace GLTFImporter {

		void loadScene(std::string _path, glm::mat4 baseTransform, ResourceManagers& resourceManagers, ECS& ecs, MeshNodeOp meshOperator, CameraNodeOp cameraOperator) {
			std::string path = _path;
			// Fire and forget 
			ServiceLocator<JobSystem>::ref().run([path, baseTransform, &resourceManagers, &ecs, meshOperator, cameraOperator]() {
				TRACY_ZONEN("GLTFImpoter::LoadScene");

				tinygltf::Model model;
				tinygltf::TinyGLTF loader;
				std::string err;
				std::string warn;

				bool ret = false;
				// Skip tinygltf's serial decode so _decodeImages can decode wide
				// External files never get here, see TINYGLTF_NO_EXTERNAL_IMAGE
				loader.SetImageLoader([](tinygltf::Image* image, const int, std::string*, std::string*, int, int, const unsigned char* bytes, int size, void*) {
					image->as_is = true;
					if (image->bufferView == -1) {
						image->image.assign(bytes, bytes + size); // A bufferView image's bytes already live in model.buffers
					}
					return true;
				}, nullptr);
				NEO_LOG_I("Loading gltf %s", path.c_str());
				if (path.size() > 5 && path.find(".gltf", path.size() - 5) != std::string::npos) {
					TRACY_ZONEN("LoadASCIIFromFile");
					ret = loader.LoadASCIIFromFile(&model, &err, &warn, path.c_str());
				}
				else if (path.size() > 4 && path.find(".glb", path.size() - 4) != std::string::npos) {
					TRACY_ZONEN("LoadBinaryFromFile");
					ret = loader.LoadBinaryFromFile(&model, &err, &warn, path.c_str());
				}

				if (!warn.empty()) {
					NEO_LOG_W("tingltf Warning: %s", warn.c_str());
				}
				if (!err.empty()) {
					NEO_FAIL("tinygltf Error: %s", err.c_str());
				}

				NEO_ASSERT(ret, "tinygltf failed to parse %s", path.c_str());
				if (!ret) {
					return;
				}

				// Translate tinygltf::Model to Loader::GltfScene
				if (model.lights.size()) {
					NEO_LOG_W("%s contains lights - ignoring", path.c_str());
				}
				if (model.cameras.size()) {
					NEO_LOG_W("%s contains cameras - ignoring", path.c_str());
				}
				if (model.defaultScene < 0 || model.scenes.size() > 1) {
					NEO_FAIL("%s has multiple scenes. Just using the default", path.c_str());
				}
				if (!model.extensions.empty()) {
					NEO_LOG_W("%s has extensions??", path.c_str());
				}
				if (!model.extensionsRequired.empty()) {
					NEO_FAIL("%s has required extensions", path.c_str());
				}

				const DecodedImages images = _decodeImages(model, std::filesystem::u8path(path).parent_path()); // TODO - Loader should be responsible for dealing with all path-stitching via std::filesystem
				_processNodes(path.c_str(), model.scenes[model.defaultScene].nodes, resourceManagers, model, images, baseTransform, ecs, meshOperator, cameraOperator);

				NEO_LOG_I("Successfully imported %s", path.c_str());
			}, JobPriority::Low);
		}
	}
}
