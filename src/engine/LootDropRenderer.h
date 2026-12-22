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

inline void RenderLootBag(sf::RenderTarget& target, const LootDrop& drop, sf::Vector2f position, const sf::Texture* texture)
{
	if (texture)
	{
		const sf::Vector2u size = texture->getSize();
		if (size.x >= 6 && size.y > 0 && size.x % 6 == 0)
		{
			const int frameWidth = static_cast<int>(size.x / 6);
			const int frameHeight = static_cast<int>(size.y);
			const auto frameIndex = (std::min)(static_cast<std::size_t>(drop.elapsed / LootDrop::landingDuration * 6.0f), std::size_t{ 5 });
			sf::Sprite sprite(*texture);
			sprite.setTextureRect(sf::IntRect{ { static_cast<int>(frameIndex) * frameWidth, 0 }, { frameWidth, frameHeight } });
			const float scale = 64.0f / static_cast<float>(frameWidth);
			sprite.setOrigin({ static_cast<float>(frameWidth) * 0.5f, static_cast<float>(frameHeight) });
			sprite.setScale({ scale, scale });
			sprite.setPosition(position);
			target.draw(sprite);
			return;
		}
	}

	static bool invalidSheetReported = false;
	if (texture && !invalidSheetReported)
	{
		std::fprintf(stderr, "Loot bag sprite sheet must contain six equal horizontal frames.\n");
		invalidSheetReported = true;
	}

	sf::RectangleShape bagBody({ 20.0f, 24.0f });
	bagBody.setOrigin({ 10.0f, 24.0f });
	bagBody.setPosition(position);
	bagBody.setFillColor(sf::Color(132, 82, 38));
	bagBody.setOutlineColor(sf::Color(55, 34, 20));
	bagBody.setOutlineThickness(2.0f);
	target.draw(bagBody);
	sf::RectangleShape tie({ 8.0f, 4.0f });
	tie.setOrigin({ 4.0f, 4.0f });
	tie.setPosition(position + sf::Vector2f{ 0.0f, -23.0f });
	tie.setFillColor(sf::Color(184, 132, 67));
	target.draw(tie);
}

inline void RenderLootDrop(sf::RenderTarget& target, const LootDrop& drop, sf::Vector2f position, const sf::Texture* bagTexture)
{
	if (drop.type == LootType::Bag)
	{
		RenderLootBag(target, drop, position, bagTexture);
		return;
	}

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
