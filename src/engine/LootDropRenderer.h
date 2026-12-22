#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "LootDrops.h"

inline void RenderDroppedCoin(sf::RenderTarget& target, sf::Vector2f center, bool shimmer)
{
	const auto drawPart = [&](float x, float y, float width, float height, sf::Color color)
	{
		sf::RectangleShape part({ width, height });
		part.setPosition(center + sf::Vector2f{ x, y });
		part.setFillColor(color);
		target.draw(part);
	};
	const sf::Color rim(135, 79, 20);
	drawPart(-3.0f, -5.0f, 6.0f, 10.0f, rim);
	drawPart(-5.0f, -4.0f, 10.0f, 8.0f, rim);
	drawPart(-6.0f, -2.0f, 12.0f, 4.0f, rim);
	const sf::Color gold = shimmer ? sf::Color(255, 246, 165) : sf::Color(237, 177, 42);
	drawPart(-3.0f, -4.0f, 6.0f, 7.0f, gold);
	drawPart(-4.0f, -3.0f, 8.0f, 5.0f, gold);
	drawPart(-5.0f, -1.0f, 10.0f, 2.0f, gold);
	drawPart(-2.0f, -3.0f, 4.0f, 1.0f, sf::Color(255, 224, 112));
	drawPart(-2.0f, -1.0f, 1.0f, 3.0f, sf::Color(255, 224, 112));
	drawPart(1.0f, -1.0f, 1.0f, 3.0f, sf::Color(187, 116, 22));
}

inline void RenderLootDrop(sf::RenderTarget& target, const LootDrop& drop, sf::Vector2f position)
{
	const float progress = std::clamp(drop.elapsed / LootDrop::landingDuration, 0.0f, 1.0f);
	const float spread = 1.0f - (1.0f - progress) * (1.0f - progress);
	const float jump = 22.0f * std::sin(progress * std::numbers::pi_v<float>);

	sf::CircleShape shadow(1.0f, 16);
	shadow.setOrigin({ 1.0f, 1.0f });
	shadow.setPosition(position);
	shadow.setScale({ 17.0f * spread, 5.0f * spread });
	shadow.setFillColor(sf::Color(0, 0, 0, 90));
	target.draw(shadow);

	constexpr std::array<sf::Vector2f, 5> offsets{{ { -10.0f, 0.0f }, { 0.0f, 3.0f },
		{ 10.0f, 0.0f }, { -5.0f, -5.0f }, { 5.0f, -5.0f } }};
	const bool shimmer = progress >= 1.0f && std::fmod(drop.elapsed - LootDrop::landingDuration, 1.6f) < 0.25f;
	for (std::size_t i = 0; i < offsets.size(); ++i)
	{
		const sf::Vector2f center = position + offsets[i] * spread - sf::Vector2f{ 0.0f, jump };
		RenderDroppedCoin(target, center, shimmer && i == 3);
	}
}
