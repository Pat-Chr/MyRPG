#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <vector>

inline constexpr double EnemyLootDropChance = 0.3;
inline constexpr double EnemyLootBagChanceWithinDrop = 0.5;

enum class LootType
{
	Coins,
	Bag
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

struct EnemyLootRoll
{
	LootType type;
	int amount;
};

template <typename RandomEngine>
inline std::optional<EnemyLootRoll> RollEnemyLootDrop(RandomEngine& random)
{
	if (!std::bernoulli_distribution(EnemyLootDropChance)(random)) return std::nullopt;
	if (std::bernoulli_distribution(EnemyLootBagChanceWithinDrop)(random)) return EnemyLootRoll{ LootType::Bag, 0 };
	return EnemyLootRoll{ LootType::Coins, std::uniform_int_distribution<int>(1, 5)(random) };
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

struct ItemPickupNotice
{
	static constexpr float duration = 3.0f;
	std::string name;
	std::string icon;
	float elapsed = 0.0f;
	mutable bool iconLoadFailed = false;
};

inline void UpdateItemPickupNotices(std::deque<ItemPickupNotice>& notices, float deltaTime)
{
	float remaining = (std::max)(0.0f, deltaTime);
	while (!notices.empty() && remaining > 0.0f)
	{
		const float timeLeft = ItemPickupNotice::duration - notices.front().elapsed;
		if (remaining < timeLeft)
		{
			notices.front().elapsed += remaining;
			break;
		}
		remaining -= timeLeft;
		notices.pop_front();
	}
}

inline void UpdateLootDrops(std::vector<LootDrop>& drops, float deltaTime)
{
	for (LootDrop& drop : drops) drop.elapsed += (std::max)(0.0f, deltaTime);
}

inline bool CollectLootDrop(std::vector<LootDrop>& drops, std::size_t index, std::uint64_t& balance)
{
	LootDrop& drop = drops[index];
	if (drop.type == LootType::Bag)
	{
		drops.erase(drops.begin() + index);
		return true;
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
