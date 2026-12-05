#pragma once

#include <algorithm>
#include <cmath>

#include <SFML/Graphics/Rect.hpp>
#include <SFML/Graphics/View.hpp>
#include <SFML/System/Vector2.hpp>

namespace GameLoopSupport
{
inline constexpr float MaxFrameDeltaSeconds = 0.05f;

inline float ClampFrameDelta(float deltaTime)
{
	if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return 0.0f;
	return (std::min)(deltaTime, MaxFrameDeltaSeconds);
}

inline sf::FloatRect ComputeLetterboxViewport(sf::Vector2u windowSize, sf::Vector2u baseResolution)
{
	if (windowSize.x == 0u || windowSize.y == 0u || baseResolution.x == 0u || baseResolution.y == 0u)
	{
		return { { 0.0f, 0.0f }, { 1.0f, 1.0f } };
	}

	const float windowRatio = static_cast<float>(windowSize.x) / static_cast<float>(windowSize.y);
	const float baseRatio = static_cast<float>(baseResolution.x) / static_cast<float>(baseResolution.y);

	if (windowRatio > baseRatio)
	{
		const float width = baseRatio / windowRatio;
		const float left = (1.0f - width) * 0.5f;
		return { { left, 0.0f }, { width, 1.0f } };
	}

	if (windowRatio < baseRatio)
	{
		const float height = windowRatio / baseRatio;
		const float top = (1.0f - height) * 0.5f;
		return { { 0.0f, top }, { 1.0f, height } };
	}

	return { { 0.0f, 0.0f }, { 1.0f, 1.0f } };
}

inline sf::View CreateLetterboxView(sf::Vector2u windowSize, sf::Vector2u baseResolution)
{
	sf::View view;
	view.setSize({ static_cast<float>(baseResolution.x), static_cast<float>(baseResolution.y) });
	view.setCenter({ static_cast<float>(baseResolution.x) * 0.5f,
		static_cast<float>(baseResolution.y) * 0.5f });
	view.setViewport(ComputeLetterboxViewport(windowSize, baseResolution));
	return view;
}
}
