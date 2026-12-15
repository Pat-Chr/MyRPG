#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>

inline constexpr double EnemyCoinDropChance = 0.3;

struct CoinDrop
{
	static constexpr float landingDuration = 0.65f;
	static constexpr float halfWidth = 16.0f;
	static constexpr float halfHeight = 8.0f;

	float x;
	float y;
	int amount;
	float elapsed = 0.0f;
	bool overflowReported = false;
};

template <typename RandomEngine>
inline int RollEnemyCoinDrop(RandomEngine& random)
{
	if (!std::bernoulli_distribution(EnemyCoinDropChance)(random)) return 0;
	return std::uniform_int_distribution<int>(1, 5)(random);
}

struct CoinPickupNotice
{
	static constexpr float duration = 1.0f;
	static constexpr float flashDuration = 0.3f;
	std::uint64_t amount;
	float elapsed = 0.0f;
};

inline void UpdateCoinPickupNotices(std::vector<CoinPickupNotice>& notices, float deltaTime)
{
	for (CoinPickupNotice& notice : notices) notice.elapsed += (std::max)(0.0f, deltaTime);
	std::erase_if(notices, [](const CoinPickupNotice& notice) { return notice.elapsed >= CoinPickupNotice::duration; });
}

inline void UpdateCoinDrops(std::vector<CoinDrop>& drops, float deltaTime)
{
	for (CoinDrop& drop : drops) drop.elapsed += (std::max)(0.0f, deltaTime);
}

inline bool CollectCoinDrop(std::vector<CoinDrop>& drops, std::size_t index, std::uint64_t& balance)
{
	CoinDrop& drop = drops[index];
	const auto amount = static_cast<std::uint64_t>(drop.amount);
	if (amount > (std::numeric_limits<std::uint64_t>::max)() - balance)
	{
		if (!drop.overflowReported)
		{
			std::fprintf(stderr, "Cannot collect coin drop: player coin balance would overflow.\n");
			drop.overflowReported = true;
		}
		return false;
	}
	balance += amount;
	drops.erase(drops.begin() + index);
	return true;
}
