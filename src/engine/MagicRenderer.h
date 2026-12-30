#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

#include "MagicEffectRegistry.h"
#include "MagicEffects.h"

inline sf::Shader* GetSparkleAuraShader()
{
	static std::optional<sf::Shader> shader = []() -> std::optional<sf::Shader>
	{
		if (!sf::Shader::isAvailable())
		{
			std::fprintf(stderr, "Shaders are not available for the sparkle aura.\n");
			return std::nullopt;
		}
		std::optional<sf::Shader> loaded(std::in_place);
		if (!loaded->loadFromFile("Assets/Shaders/Effects/sparkle_aura.frag", sf::Shader::Type::Fragment))
		{
			std::fprintf(stderr, "Failed to load sparkle aura shader.\n");
			return std::nullopt;
		}
		loaded->setUniform("texture", sf::Shader::CurrentTexture);
		return loaded;
	}();
	return shader ? &*shader : nullptr;
}

inline void RenderSparkleAura(sf::RenderTarget& target, sf::Vector2f center, float size, float time)
{
	sf::Shader* shader = GetSparkleAuraShader();
	if (!shader) return;
	const float half = size * 0.5f;
	sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
	quad[0] = sf::Vertex({ center.x - half, center.y - half }, sf::Color::White, { 0.0f, 0.0f });
	quad[1] = sf::Vertex({ center.x + half, center.y - half }, sf::Color::White, { 1.0f, 0.0f });
	quad[2] = sf::Vertex({ center.x - half, center.y + half }, sf::Color::White, { 0.0f, 1.0f });
	quad[3] = sf::Vertex({ center.x + half, center.y + half }, sf::Color::White, { 1.0f, 1.0f });
	shader->setUniform("spriteMode", 0);
	shader->setUniform("time", time);
	target.draw(quad, shader);
}

inline void RenderIceBlock(sf::RenderTarget& target, sf::Vector2f center, float size, float progress)
{
	static std::optional<sf::Shader> shader = []() -> std::optional<sf::Shader>
	{
		if (!sf::Shader::isAvailable())
		{
			std::fprintf(stderr, "Shaders are not available for the ice block.\n");
			return std::nullopt;
		}
		std::optional<sf::Shader> loaded(std::in_place);
		if (!loaded->loadFromFile("Assets/Shaders/Effects/magic_effect.vert", "Assets/Shaders/Effects/ice_block.frag"))
		{
			std::fprintf(stderr, "Failed to load ice block shader.\n");
			return std::nullopt;
		}
		return loaded;
	}();
	if (!shader) return;
	const float half = size * 0.5f;
	sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
	quad[0] = sf::Vertex({ center.x - half, center.y - half }, sf::Color::White, { 0.0f, 0.0f });
	quad[1] = sf::Vertex({ center.x + half, center.y - half }, sf::Color::White, { 1.0f, 0.0f });
	quad[2] = sf::Vertex({ center.x - half, center.y + half }, sf::Color::White, { 0.0f, 1.0f });
	quad[3] = sf::Vertex({ center.x + half, center.y + half }, sf::Color::White, { 1.0f, 1.0f });
	shader->setUniform("progress", std::clamp(progress, 0.0f, 1.0f));
	target.draw(quad, &*shader);
}

// World effects follow the camera; screen effects fill the logical viewport independently of the trigger position.
inline void RenderMagicEffects(sf::RenderTarget& target, const MagicEffects& effects,
							   float cameraX, float cameraY, float viewportWidth, float viewportHeight)
{
	for (const MagicEffect& effect : effects.active)
	{
		const MagicEffectDefinition* definition = FindMagicEffectDefinition(effect.type);
		if (definition == nullptr)
		{
			continue;
		}

		sf::Shader* shader = GetMagicShader(effect.type);
		if (shader == nullptr)
		{
			continue;
		}

		const bool screenMode = definition->mode == MagicEffectMode::Screen;
		const float half = definition->quadSize * 0.5f;
		const float cx = effect.x - cameraX + viewportWidth * 0.5f;
		const float cy = effect.y - cameraY + viewportHeight * 0.5f;
		const float left = screenMode ? 0.0f : cx - half;
		const float top = screenMode ? 0.0f : cy - half;
		const float right = screenMode ? viewportWidth : cx + half;
		const float bottom = screenMode ? viewportHeight : cy + half;
		const float progress = std::clamp(effect.elapsed / effect.duration, 0.0f, 1.0f);

		sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
		quad[0] = sf::Vertex({ left, top }, sf::Color::White, { 0.0f, 0.0f });
		quad[1] = sf::Vertex({ right, top }, sf::Color::White, { 1.0f, 0.0f });
		quad[2] = sf::Vertex({ left, bottom }, sf::Color::White, { 0.0f, 1.0f });
		quad[3] = sf::Vertex({ right, bottom }, sf::Color::White, { 1.0f, 1.0f });

		shader->setUniform("progress", progress);
		if (screenMode)
		{
			shader->setUniform("resolution", sf::Glsl::Vec2(viewportWidth, viewportHeight));
		}

		sf::RenderStates states;
		states.shader = shader;
		states.blendMode = sf::BlendAdd;
		target.draw(quad, states);
	}
	for (const MagicLightningLink& link : effects.lightningLinks)
	{
		const float dx = link.endX - link.startX, dy = link.endY - link.startY;
		const float distance = std::hypot(dx, dy);
		if (distance <= 0.001f) continue;
		const float nx = -dy / distance, ny = dx / distance;
		const float fade = std::clamp(1.0f - link.elapsed / MagicLightningLink::duration, 0.0f, 1.0f);
		constexpr int segments = 12;
		sf::VertexArray bolt(sf::PrimitiveType::TriangleStrip, (segments + 1) * 2);
		for (int i = 0; i <= segments; ++i)
		{
			const float t = static_cast<float>(i) / segments;
			const float envelope = std::sin(t * 3.14159265f);
			const float jitter = envelope * (std::sin(i * 5.3f + link.elapsed * 58.0f) * 10.0f +
				std::sin(i * 2.7f - link.elapsed * 39.0f) * 5.0f);
			const float x = link.startX - cameraX + viewportWidth * 0.5f + dx * t + nx * jitter;
			const float y = link.startY - cameraY + viewportHeight * 0.5f + dy * t + ny * jitter;
			const sf::Color color(190, 225, 255, static_cast<std::uint8_t>(255.0f * fade));
			bolt[i * 2] = sf::Vertex({ x + nx * 3.0f, y + ny * 3.0f }, color);
			bolt[i * 2 + 1] = sf::Vertex({ x - nx * 3.0f, y - ny * 3.0f }, color);
		}
		target.draw(bolt, sf::BlendAdd);
	}
}
