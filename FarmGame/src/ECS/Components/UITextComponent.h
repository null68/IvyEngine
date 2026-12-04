#pragma once

#include <memory>
#include <glm.hpp>

#include "../Component.h"
#include "../../Graphics/Font/Font.h"
#include "../../Graphics/Shader/ShaderProgram.h"

namespace Engine {
	class UITextComponent : public Component {
	public:
		std::string Text;

		glm::vec2 Position{ 0.0f, 0.0f };
		glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };

		float Scale = 1.0f;
		bool Visible = true;
		int ZOrder = 0;

		std::shared_ptr<Font> font;
		std::shared_ptr<ShaderProgram> shader;
	};
}