#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>

#include <glad/glad.h>

#include "AssetManager.h"

namespace Engine {
	const char* AssetManager::LoadShaderFile(const char* filePath) {
		std::string shaderCode;

		std::ifstream shaderFile(filePath);
		if (shaderFile.is_open()) {
			std::string line;
			while (std::getline(shaderFile, line)) {
				shaderCode += line + "\n";
			}
			shaderFile.close();
		}
		else {
			std::cerr << "Failed to open shader file: " << filePath << std::endl;
			return nullptr;
		}
		char* shaderCodeCStr = new char[shaderCode.size() + 1];
		strcpy_s(shaderCodeCStr, shaderCode.size() + 1, shaderCode.c_str());
		return shaderCodeCStr;
	}

	bool AssetManager::LoadGLTFModel(const std::string& filePath, tg3_model& model) {
		tg3_parse_options opts;
		tg3_error_stack errors;

		tg3_parse_options_init(&opts);
		tg3_error_stack_init(&errors);

		tg3_error_code err = tg3_parse_file(&model, &errors, filePath.c_str(), (uint32_t) filePath.size(), &opts);

		if (err != TG3_OK) {
			for (uint32_t i = 0; i < errors.count; i++) {
				fprintf(stderr, "[%d] %s\n", (int)errors.entries[i].severity,
					errors.entries[i].message ? errors.entries[i].message : "(null)");
			}

			tg3_error_stack_free(&errors);
			tg3_model_free(&model);

			return false;
		}

		tg3_error_stack_free(&errors);

		return true;
	}
    bool AssetManager::LoadFont(const std::string& filePath, Font& font, unsigned int pixelSize) {
        FT_Library lib = nullptr;

        if (FT_Init_FreeType(&lib)) {
            std::cerr << "Could not init FreeType Library" << std::endl;
            return false;
        }

        FT_Face face = nullptr;

        if (FT_New_Face(lib, filePath.c_str(), 0, &face)) {
            std::cerr << "Failed to load font: " << filePath << std::endl;
            FT_Done_FreeType(lib);
            return false;
        }

        if (FT_Set_Pixel_Sizes(face, 0, pixelSize)) {
            std::cerr << "Failed to set font pixel size" << std::endl;
            FT_Done_Face(face);
            FT_Done_FreeType(lib);
            return false;
        }

        int atlasWidth = 1024;
        int atlasHeight = 512;
        int padding = 1;

        std::vector<unsigned char> atlas(
            atlasWidth * atlasHeight, 0
        );

        std::unordered_map<unsigned char, Glyph> glyphs;

        int x = padding;
        int y = padding;
        int rowHeight = 0;

        GLint previousUnpackAlignment = 4;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousUnpackAlignment);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

        for (unsigned int c = 0; c < 128; ++c) {
            if (FT_Load_Char(face, c, FT_LOAD_RENDER)) {
                continue;
            }

            FT_GlyphSlot slot = face->glyph;
            const FT_Bitmap& bitmap = slot->bitmap;

            Glyph glyph;
            glyph.m_Width = static_cast<int>(bitmap.width);
            glyph.m_Height = static_cast<int>(bitmap.rows);
            glyph.m_BearingX = slot->bitmap_left;
            glyph.m_BearingY = slot->bitmap_top;
            glyph.m_Advance = static_cast<unsigned>(slot->advance.x >> 6);

            if (glyph.m_Width > 0 && glyph.m_Height > 0) {
                if (x + glyph.m_Width + padding > atlasWidth) {
                    x = padding;
                    y += rowHeight + padding;
                    rowHeight = 0;
                }

                if (y + glyph.m_Height + padding > atlasHeight) {
                    std::cerr << "Font atlas is too small" << std::endl;
                    glPixelStorei(GL_UNPACK_ALIGNMENT, previousUnpackAlignment);
                    FT_Done_Face(face);
                    FT_Done_FreeType(lib);
                    return false;
                }

                for (int row = 0; row < glyph.m_Height; ++row) {
                    const unsigned char* source =
                        bitmap.buffer + row * bitmap.pitch;

                    std::copy(
                        source,
                        source + glyph.m_Width,
                        atlas.data() + (y + row) * atlasWidth + x
                    );
                }

                glyph.m_U0 = static_cast<float>(x) / atlasWidth;
                glyph.m_V0 = static_cast<float>(y) / atlasHeight;
                glyph.m_U1 = static_cast<float>(x + glyph.m_Width) / atlasWidth;
                glyph.m_V1 = static_cast<float>(y + glyph.m_Height) / atlasHeight;

                x += glyph.m_Width + padding;
                rowHeight = std::max(rowHeight, glyph.m_Height);
            }

            glyphs.emplace(static_cast<unsigned char>(c), glyph);
        }

        glPixelStorei(GL_UNPACK_ALIGNMENT, previousUnpackAlignment);

        FT_Done_Face(face);
        FT_Done_FreeType(lib);

        std::unique_ptr<Texture> texture = std::make_unique<Texture>(atlas.data(), atlasWidth, atlasHeight, 1);

        font.m_Texture = std::move(texture);
        font.m_Glyphs = std::move(glyphs);
        font.m_PixelSize = static_cast<int>(pixelSize);

        return true;
    }
}