#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>

inline constexpr double EnemyLootDropChance = 0.3;

enum class LootType
{
	Coins
};

struct LootDrop
{
	static constexpr float landingDuration = 0.65f;
	static constexpr float halfWidth = 16.0f;
	static constexpr float halfHeight = 8.0f;

	float x;
	float y;
	int amount;
	float elapsed = 0.0f;
	bool overflowReported = false;
	LootType type = LootType::Coins;
};

template <typename RandomEngine>
inline int RollEnemyLootDrop(RandomEngine& random)
{
	if (!std::bernoulli_distribution(EnemyLootDropChance)(random)) return 0;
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

inline void UpdateLootDrops(std::vector<LootDrop>& drops, float deltaTime)
{
	for (LootDrop& drop : drops) drop.elapsed += (std::max)(0.0f, deltaTime);
}

inline bool CollectLootDrop(std::vector<LootDrop>& drops, std::size_t index, std::uint64_t& balance)
{
	LootDrop& drop = drops[index];
	if (drop.type != LootType::Coins)
	{
		std::fprintf(stderr, "Cannot collect unsupported loot type.\n");
		return false;
	}
	const auto amount = static_cast<std::uint64_t>(drop.amount);
	if (amount > (std::numeric_limits<std::uint64_t>::max)() - balance)
	{
		if (!drop.overflowReported)
		{
			std::fprintf(stderr, "Cannot collect coin loot: player coin balance would overflow.\n");
			drop.overflowReported = true;
		}
		return false;
	}
	balance += amount;
	drops.erase(drops.begin() + index);
	return true;
}
