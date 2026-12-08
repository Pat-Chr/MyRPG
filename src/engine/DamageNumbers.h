#pragma once

#include <algorithm>
#include <random>
#include <string>
#include <vector>

inline float RandomDamageNumberHorizontalDistance()
{
	static std::mt19937 random(std::random_device{}());
	const float distance = std::uniform_real_distribution<float>(24.0f, 48.0f)(random);
	return std::bernoulli_distribution(0.5)(random) ? distance : -distance;
}

struct DamageNumber
{
	static constexpr float normalDuration = 0.9f;
	static constexpr float fullPowerDuration = 1.2f;
	static constexpr float maximumBounceHeight = 36.0f;

	DamageNumber(int damage, float positionX, float positionY, bool isFullPower = false)
		: text(std::to_string(damage)), value(damage), x(positionX), y(positionY),
		  horizontalDistance(RandomDamageNumberHorizontalDistance()), fullPower(isFullPower) {}

	float Duration() const { return fullPower ? fullPowerDuration : normalDuration; }

	std::string text;
	int value;
	float x = 0.0f;
	float y = 0.0f;
	float horizontalDistance;
	bool fullPower;
	float elapsed = 0.0f;
};

inline constexpr float DamageNumberScale(int damage, bool fullPower = false)
{
	const float baseScale = 0.75f + 0.75f * static_cast<float>(std::clamp(damage, 0, 1000)) / 1000.0f;
	return baseScale * (fullPower ? 1.3f : 1.0f);
}

// Advances each floating damage number and removes entries after their display duration.
inline void UpdateDamageNumbers(std::vector<DamageNumber>& numbers, float deltaTime)
{
	for (DamageNumber& number : numbers) number.elapsed += deltaTime;
	std::erase_if(numbers, [](const DamageNumber& number) { return number.elapsed >= number.Duration(); });
}
