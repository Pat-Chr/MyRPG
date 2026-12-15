#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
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
			text.setFillColor(sf::Color(255, 60, 60));
			text.setOutlineColor(sf::Color(40, 10, 10));
			text.setOutlineThickness(2.0f);
			const sf::FloatRect bounds = text.getLocalBounds();
			text.setPosition({ static_cast<float>(i) * cellWidth + (cellWidth - bounds.size.x) * 0.5f - bounds.position.x,
				(cellHeight - bounds.size.y) * 0.5f - bounds.position.y });
			atlas.draw(text);
		}
		advance = font.getGlyph(U'0', characterSize, true).advance + 1.0f;
		atlas.display();
		shader.setUniform("texture", sf::Shader::CurrentTexture);
		shader.setUniform("maximumBounceHeight", DamageNumber::maximumBounceHeight);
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
		if (number.text.empty() || number.elapsed >= number.Duration()) continue;
		const float scale = DamageNumberScale(number.value, number.fullPower);
		const float width = DamageNumberRenderResources::cellWidth * scale;
		const float height = DamageNumberRenderResources::cellHeight * scale;
		const float advance = resources.advance * scale;
		const float progress = std::clamp(number.elapsed / number.Duration(), 0.0f, 1.0f);
		const float centerX = number.x - cameraX + viewportWidth * 0.5f + number.horizontalDistance * progress;
		const float centerY = number.y - cameraY + viewportHeight * 0.5f;
		const float textWidth = static_cast<float>(number.text.size() - 1) * advance + width;
		if (centerX + textWidth * 0.5f < 0.0f || centerX - textWidth * 0.5f > viewportWidth ||
			centerY + height * 0.5f < 0.0f ||
			centerY - height * 0.5f - DamageNumber::maximumBounceHeight > viewportHeight) continue;
		const float remaining = 1.0f - progress;
		const sf::Color timing(255, 255, 255, static_cast<std::uint8_t>(std::lround(remaining * 255.0f)));
		float x = centerX - textWidth * 0.5f;
		const float y = centerY - height * 0.5f;
		for (char character : number.text)
		{
			const std::size_t index = DamageNumberRenderResources::characters.find(character);
			if (index == std::string_view::npos)
			{
				std::fprintf(stderr, "Damage numbers: unsupported character '%c'.\n", character);
				x += advance;
				continue;
			}
			const float u = static_cast<float>(index) * DamageNumberRenderResources::cellWidth;
			const float uRight = u + DamageNumberRenderResources::cellWidth;
			const float vBottom = DamageNumberRenderResources::cellHeight;
			const sf::Vertex topLeft({ x, y }, timing, { u, 0 });
			const sf::Vertex topRight({ x + width, y }, timing, { uRight, 0 });
			const sf::Vertex bottomLeft({ x, y + height }, timing, { u, vBottom });
			const sf::Vertex bottomRight({ x + width, y + height }, timing, { uRight, vBottom });
			vertices.insert(vertices.end(), { topLeft, bottomLeft, topRight, topRight, bottomLeft, bottomRight });
			x += advance;
		}
	}
	if (vertices.empty()) return;
	sf::RenderStates states;
	states.texture = &resources.atlas.getTexture();
	states.shader = &resources.shader;
	target.draw(vertices.data(), vertices.size(), sf::PrimitiveType::Triangles, states);
}
