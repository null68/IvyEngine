#pragma once

#include <unordered_map>
#include <tiny_gltf_v3.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include "../Graphics/Font/Font.h"

namespace Engine {
		class AssetManager {
	public:
		static const char* LoadShaderFile(const char* filePath);
		static bool LoadGLTFModel(const std::string& filePath, tg3_model& model);
		static bool LoadFont(const std::string& filePath, Font& font, unsigned int pixelSize = 48);
	};
}