#pragma once

#include "ECS/Component/Component.hpp"
#include "Orientable.hpp"

#include <glm/glm.hpp>

#include <utility>

namespace neo {

	struct SpatialComponent : public Component, public Orientable {
		static constexpr const char* kName = "SpatialComponent";

			SpatialComponent();
			SpatialComponent(const glm::vec3 &);
			SpatialComponent(const glm::vec3 &, const glm::vec3 &);
			SpatialComponent(const glm::vec3 &, const glm::vec3 &, const glm::vec3 &);
			SpatialComponent(const glm::vec3 &, const glm::vec3 &, const glm::mat3 &);

			void imGuiEditor();

			/* Update */
			void move(const glm::vec3 &);
			void resize(const glm::vec3 &);
			void rotate(const glm::mat3 &);

			/* Setters */
			void setPosition(const glm::vec3 &);
			void setScale(const glm::vec3 &);
			void setScale(const float);
			void setOrientation(const glm::mat3 &);
			void setModelMatrix(const glm::mat4 &);
			void setUVW(const glm::vec3 &, const glm::vec3 &, const glm::vec3 &);
			void setDirty();

			/* Getters */
			glm::vec3 getPosition() const { return mPosition; }
			glm::vec3 getScale() const { return mScale; }
			const glm::mat4& getModelMatrix() const;
			const glm::mat3& getNormalMatrix() const;
			const glm::mat4& getView() const;

			// TEMPORARY - true if the transform was written since the last call, and resets it
			// Supports a single caller: GPUDriven::CollectObjectUpdatesSystem, which explains the long-term plan
			bool consumeChanged() { return std::exchange(mChanged, false); }

		private:
			glm::vec3 mPosition{ 0.f, 0.f, 0.f };
			glm::vec3 mScale{ 1.f, 1.f, 1.f };

			void _detModelMatrix() const;
			void _detNormalMatrix() const;
			void _detView() const;
			mutable glm::mat4 mModelMatrix;
			mutable glm::mat3 mNormalMatrix;
			mutable glm::mat4 mViewMat;
			mutable bool mModelMatrixDirty;
			mutable bool mNormalMatrixDirty;
			mutable bool mViewMatDirty;
			bool mChanged = true;
	};

};

