#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <vector>

#include "DamageNumbers.h"
#include "MenuFont.h"

struct DamageNumberRenderResources
{
	static constexpr unsigned int cellWidth = 24;
	static constexpr unsigned int cellHeight = 36;
	static constexpr unsigned int characterSize = 24;
	static constexpr std::string_view characters = "0123456789";
	sf::RenderTexture atlas;
	sf::Shader shader;
	float advance = 0.0f;
	bool ready = false;
	std::vector<sf::Vertex> vertices;

	// Builds the character atlas and shader resources once; leaves ready false if setup fails.
	DamageNumberRenderResources()
	{
		if (!sf::Shader::isAvailable())
		{
			std::fprintf(stderr, "Damage numbers: shaders are not supported.\n");
			return;
		}
		if (!shader.loadFromFile("Assets/Shaders/Combat/damage_numbers.vert", "Assets/Shaders/Combat/damage_numbers.frag"))
		{
			std::fprintf(stderr, "Damage numbers: failed to load shaders.\n");
			return;
		}
		sf::Font font;
		if (!LoadMenuFont(font))
		{
			std::fprintf(stderr, "Damage numbers: failed to load font.\n");
			return;
		}
		if (!atlas.resize({ cellWidth * static_cast<unsigned int>(characters.size()), cellHeight }))
		{
			std::fprintf(stderr, "Damage numbers: failed to create character atlas.\n");
			return;
		}
		atlas.clear(sf::Color::Transparent);
		for (std::size_t i = 0; i < characters.size(); ++i)
		{
			sf::Text text(font, std::string(1, characters[i]), characterSize);
			text.setStyle(sf::Text::Bold);
			text.setFillColor(sf::Color(255, 224, 110));
			text.setOutlineColor(sf::Color(40, 22, 10));
			text.setOutlineThickness(2.0f);
			const sf::FloatRect bounds = text.getLocalBounds();
			text.setPosition({ static_cast<float>(i) * cellWidth + (cellWidth - bounds.size.x) * 0.5f - bounds.position.x,
				(cellHeight - bounds.size.y) * 0.5f - bounds.position.y });
			atlas.draw(text);
		}
		advance = font.getGlyph(U'0', characterSize, true).advance + 1.0f;
		atlas.display();
		shader.setUniform("texture", sf::Shader::CurrentTexture);
		vertices.reserve(256);
		ready = true;
	}
};

// Returns the shared renderer resources, initializing them on first use.
inline DamageNumberRenderResources& GetDamageNumberRenderResources()
{
	static DamageNumberRenderResources resources;
	return resources;
}

// Initializes the shared character atlas before damage numbers need to be drawn.
inline void PreloadDamageNumberRenderer()
{
	GetDamageNumberRenderResources();
}

// Draws visible damage numbers in camera-relative screen space with timed alpha fading.
inline void RenderDamageNumbers(sf::RenderTarget& target, const std::vector<DamageNumber>& numbers,
	float cameraX, float cameraY, float viewportWidth, float viewportHeight)
{
	if (numbers.empty()) return;
	DamageNumberRenderResources& resources = GetDamageNumberRenderResources();
	if (!resources.ready) return;
	auto& vertices = resources.vertices;
	vertices.clear();
	for (const DamageNumber& number : numbers)
	{
		if (number.text.empty() || number.elapsed >= DamageNumber::duration) continue;
		const float width = DamageNumberRenderResources::cellWidth;
		const float height = DamageNumberRenderResources::cellHeight;
		const float centerX = number.x - cameraX + viewportWidth * 0.5f;
		const float centerY = number.y - cameraY + viewportHeight * 0.5f;
		const float textWidth = static_cast<float>(number.text.size() - 1) * resources.advance + width;
		if (centerX + textWidth * 0.5f < -8.0f || centerX - textWidth * 0.5f > viewportWidth ||
			centerY + height * 0.5f < 0.0f || centerY - height * 0.5f > viewportHeight + 48.0f) continue;
		const float remaining = std::clamp(1.0f - number.elapsed / DamageNumber::duration, 0.0f, 1.0f);
		const sf::Color timing(255, 255, 255, static_cast<std::uint8_t>(std::lround(remaining * 255.0f)));
		float x = centerX - textWidth * 0.5f;
		const float y = centerY - height * 0.5f;
		for (char character : number.text)
		{
			const std::size_t index = DamageNumberRenderResources::characters.find(character);
			if (index == std::string_view::npos)
			{
				std::fprintf(stderr, "Damage numbers: unsupported character '%c'.\n", character);
				x += resources.advance;
				continue;
			}
			const float u = static_cast<float>(index) * width;
			const sf::Vertex topLeft({ x, y }, timing, { u, 0 });
			const sf::Vertex topRight({ x + width, y }, timing, { u + width, 0 });
			const sf::Vertex bottomLeft({ x, y + height }, timing, { u, height });
			const sf::Vertex bottomRight({ x + width, y + height }, timing, { u + width, height });
			vertices.insert(vertices.end(), { topLeft, bottomLeft, topRight, topRight, bottomLeft, bottomRight });
			x += resources.advance;
		}
	}
	if (vertices.empty()) return;
	sf::RenderStates states;
	states.texture = &resources.atlas.getTexture();
	states.shader = &resources.shader;
	target.draw(vertices.data(), vertices.size(), sf::PrimitiveType::Triangles, states);
}
