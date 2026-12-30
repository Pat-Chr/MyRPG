#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <random>

#include "AnimationLoader.h"
#include "GameTypes.h"

// Returns whether an NPC can still participate in gameplay, including NPCs with infinite health.
inline bool IsNpcAlive(const MapObject& npc)
{
	return npc.infiniteHealth || npc.health > 0;
}

// Checks whether an NPC uses a dedicated static-frame animation instead of directional clips.
inline bool IsStationaryNpc(const MapObject& npc)
{
	if (npc.type != MapObjectType::Npc || npc.hasTile) return false;
	const NpcAnimations* animations = GetNpcAnimations(npc.spritePath);
	return animations && (*animations)[NpcStaticClip].has_value();
}

// Applies gameplay defaults associated with known NPC assets.
inline void ApplyNpcAssetDefaults(MapObject& npc)
{
	if (npc.type == MapObjectType::Npc && std::filesystem::path(npc.spritePath).stem() == "TrainingDummy1")
	{
		npc.infiniteHealth = true;
		npc.passive = true;
		npc.enemy = true;
	}
	else if (npc.type == MapObjectType::Npc && std::filesystem::path(npc.spritePath).stem() == "enemy_bandit_1")
	{
		npc.passive = false;
		npc.enemy = true;
	}
}

inline int DefaultNpcHealth(const MapObject& npc)
{
	return npc.enemy ? npc.level * 10 : 100;
}

// Tests whether a living enemy NPC overlaps the player's forward-facing melee area.
inline bool IsNpcInPlayerAttackRange(const Player& player, const MapObject& npc)
{
	if (npc.type != MapObjectType::Npc || !npc.enemy || !IsNpcAlive(npc)) return false;
	constexpr float reach = 48.0f;
	constexpr float halfWidth = 24.0f;
	constexpr float targetHalfSize = Player::hitboxSize * 0.5f;
	const float dx = npc.x - player.x;
	const float dy = Player::HitboxCenterY(npc.y) - Player::HitboxCenterY(player.y);
	float forward = 0.0f, side = 0.0f;
	switch (CardinalPlayerDirection(player.direction))
	{
	case PlayerDirection::Down: forward = dy; side = dx; break;
	case PlayerDirection::Up: forward = -dy; side = dx; break;
	case PlayerDirection::Left: forward = -dx; side = dy; break;
	case PlayerDirection::Right: forward = dx; side = dy; break;
	default: return false;
	}
	return forward > 0.0f && forward - targetHalfSize < reach &&
		std::abs(side) - targetHalfSize < halfWidth;
}

// Applies damage to a living enemy and records its hit reaction and floating damage number.
inline bool ApplyNpcDamage(GameState& game, MapObject& npc, int damage, bool fullPower = false)
{
	if (damage < 0)
	{
		std::fprintf(stderr, "Invalid damage %d for NPC '%s'\n", damage, npc.id.c_str());
		return false;
	}
	if (npc.type != MapObjectType::Npc || !npc.enemy || !IsNpcAlive(npc)) return false;
	npc.attackStunRemaining = MapObject::attackStunDuration;
	npc.hitFlashRemaining = MapObject::hitFlashDuration;
	npc.npcAttacking = false;
	npc.npcAttackElapsed = 0.0f;
	if (damage > 0)
	{
		if (!npc.infiniteHealth) npc.health = (std::max)(0, npc.health - damage);
		if (!IsNpcAlive(npc))
		{
			npc.fireTicksRemaining = 0;
			npc.fireTimeUntilTick = 0.0;
			npc.frostRemaining = 0.0f;
			npc.vortexRecoveryRemaining = 0.0f;
			static std::mt19937 random(std::random_device{}());
			if (const auto loot = RollEnemyLootDrop(random))
			{
				LootDrop drop{ npc.x, Player::HitboxCenterY(npc.y), loot->amount };
				drop.type = loot->type;
				game.lootDrops.push_back(drop);
			}
		}
		const NpcAnimations* animations = GetNpcAnimations(npc.spritePath);
		npc.hitRemaining = animations && (*animations)[NpcHitClip]
			? (*animations)[NpcHitClip]->frameDuration * static_cast<float>((*animations)[NpcHitClip]->frames.size()) : 0.2f;
	}
	npc.lastDamage = damage;
	game.damageNumbers.emplace_back(damage, npc.x, npc.y - 48.0f, fullPower);
	return true;
}

inline void ApplySparkleSpell(GameState& game)
{
	game.player.sparkleRemaining = Player::sparkleDuration;
}

inline void ApplyHealSpell(GameState& game)
{
	game.player.health = (std::min)(Player::maxHealth, game.player.health + 10);
	game.healingPauseRemaining = 1.0f;
	ClearMagicEffects(game.healingEffect);
	StartMagicEffect(game.healingEffect, "heal", game.player.x, game.player.y);
	game.healingEffect.active.back().duration = 1.0f;
}

inline void UpdateHealSpell(GameState& game, float deltaTime)
{
	const float elapsed = (std::min)(game.healingPauseRemaining, (std::max)(0.0f, deltaTime));
	game.healingPauseRemaining -= elapsed;
	UpdateMagicEffects(game.healingEffect, elapsed);
	if (game.healingPauseRemaining <= 0.0f) ClearMagicEffects(game.healingEffect);
}

inline bool ApplyFireSpell(GameState& game, MapObject& npc)
{
	if (!ApplyNpcDamage(game, npc, 5)) return false;
	if (IsNpcAlive(npc))
	{
		npc.fireTicksRemaining = 5;
		npc.fireTimeUntilTick = 1.0;
	}
	return true;
}

inline bool ApplyFrostSpell(GameState& game, MapObject& npc)
{
	if (!ApplyNpcDamage(game, npc, 5)) return false;
	if (IsNpcAlive(npc))
	{
		npc.frostRemaining = MapObject::frostDuration;
		npc.npcMoving = false;
	}
	return true;
}

inline bool ApplyVortexSpell(GameState& game, MapObject& npc)
{
	const float dx = npc.x - game.player.x, dy = npc.y - game.player.y;
	const float distance = std::hypot(dx, dy);
	if (!ApplyNpcDamage(game, npc, 5)) return false;

	const auto applyKnockback = [dx, dy, distance](MapObject& target)
	{
		if (!IsNpcAlive(target)) return;
		target.vortexRecoveryRemaining = MapObject::vortexRecoveryDuration;
		target.npcMoving = false;
		if (distance > 0.0f)
		{
			target.knockbackX = dx / distance;
			target.knockbackY = dy / distance;
			target.knockbackRemaining = MapObject::knockbackDuration;
		}
		else
		{
			target.knockbackRemaining = 0.0f;
		}
	};
	applyKnockback(npc);

	constexpr float radius = 3.0f * 64.0f;
	for (MapObject& other : game.activeMap.objects)
	{
		if (&other == &npc || other.type != MapObjectType::Npc || !other.enemy || !IsNpcAlive(other) ||
			std::hypot(other.x - npc.x, other.y - npc.y) > radius) continue;
		if (ApplyNpcDamage(game, other, 2)) applyKnockback(other);
		else std::fprintf(stderr, "Could not apply vortex damage to NPC '%s'\n", other.id.c_str());
	}
	return true;
}

inline bool ApplyLightningSpell(GameState& game, MapObject& npc)
{
	if (npc.type != MapObjectType::Npc || !npc.enemy || !IsNpcAlive(npc)) return false;
	constexpr float jumpRange = 5.0f * 64.0f;
	MapObject* next = nullptr;
	float nearestDistance = jumpRange;
	for (MapObject& other : game.activeMap.objects)
	{
		if (&other == &npc || other.type != MapObjectType::Npc || !other.enemy || !IsNpcAlive(other)) continue;
		const float distance = std::hypot(other.x - npc.x, other.y - npc.y);
		if (distance <= jumpRange && (!next || distance < nearestDistance))
		{
			next = &other;
			nearestDistance = distance;
		}
	}
	if (!ApplyNpcDamage(game, npc, 5)) return false;
	if (next)
	{
		if (!ApplyNpcDamage(game, *next, 5))
		{
			std::fprintf(stderr, "Could not apply lightning damage to NPC '%s'\n", next->id.c_str());
			return true;
		}
		game.magicEffects.lightningLinks.push_back({ npc.x, npc.y, next->x, next->y });
	}
	return true;
}

inline void UpdateNpcFire(GameState& game, MapObject& npc, float deltaTime)
{
	if (npc.fireTicksRemaining <= 0 || deltaTime <= 0.0f) return;
	if (!IsNpcAlive(npc))
	{
		npc.fireTicksRemaining = 0;
		npc.fireTimeUntilTick = 0.0;
		return;
	}
	double remaining = deltaTime;
	while (npc.fireTicksRemaining > 0 && remaining >= npc.fireTimeUntilTick)
	{
		remaining -= npc.fireTimeUntilTick;
		--npc.fireTicksRemaining;
		npc.fireTimeUntilTick = 1.0;
		if (!ApplyNpcDamage(game, npc, 1))
		{
			std::fprintf(stderr, "Could not apply fire damage to NPC '%s'\n", npc.id.c_str());
			npc.fireTicksRemaining = 0;
			break;
		}
	}
	if (npc.fireTicksRemaining > 0) npc.fireTimeUntilTick -= remaining;
	else npc.fireTimeUntilTick = 0.0;
}

inline void ApplyPlayerDamage(GameState& game, int damage, bool blocked = false)
{
	if (damage < 0)
	{
		std::fprintf(stderr, "Invalid player damage %d\n", damage);
		return;
	}
	const int appliedDamage = (std::min)(game.player.health, damage);
	game.player.health -= appliedDamage;
	game.damageNumbers.emplace_back(blocked ? appliedDamage : damage, game.player.x, game.player.y - 48.0f);
}

inline void ApplyPlayerHit(GameState& game, int damage, PlayerDirection direction, bool blocked)
{
	if (damage < 0)
	{
		std::fprintf(stderr, "Invalid player damage %d\n", damage);
		return;
	}
	const int remainingDamage = blocked ? (std::max)(0, damage - Player::blockValue) : damage;
	ApplyPlayerDamage(game, remainingDamage, blocked);
	if (blocked)
	{
		game.player.blockedAmount = damage - remainingDamage;
		game.player.blockNoticeRemaining = Player::blockNoticeDuration;
	}
	game.player.kneeling = false;
	game.player.kneelElapsed = 0.0f;
	game.player.hitDirection = direction;
	game.player.hitBlocked = blocked;
	game.player.hitRemaining = Player::hitDuration;
	game.player.hitFlashRemaining = Player::hitFlashDuration;
}

// Scales base attack damage by current stamina, returning zero at or below ten percent.
inline int CalculatePlayerAttackDamage(const Player& player)
{
	if (player.attackDamage <= 0) return player.attackDamage;
	const double staminaRatio = std::clamp(static_cast<double>(player.stamina) / Player::maxStamina, 0.0, 1.0);
	if (staminaRatio <= 0.1) return 0;
	if (staminaRatio >= 1.0) return player.attackDamage;
	const double normalizedStamina = (staminaRatio - 0.1) / 0.9;
	const double damageMultiplier = 0.49 * std::sqrt(normalizedStamina) +
		0.51 * std::pow(normalizedStamina, 80.0);
	return (std::min)(player.attackDamage - 1,
		static_cast<int>(player.attackDamage * damageMultiplier));
}

// Applies the current attack's damage once to every enemy inside the melee area.
inline void ApplyPlayerAttackDamage(GameState& game)
{
	if (game.player.attackDamageApplied) return;
	game.player.attackDamageApplied = true;
	for (MapObject& npc : game.activeMap.objects)
		if (IsNpcInPlayerAttackRange(game.player, npc) &&
			ApplyNpcDamage(game, npc, game.player.currentAttackDamage, game.player.currentAttackFullPower))
		{
			if (game.player.currentAttackFullPower && IsNpcAlive(npc))
			{
				npc.knockbackRemaining = MapObject::knockbackDuration;
				npc.knockbackX = 0.0f;
				npc.knockbackY = 0.0f;
				switch (CardinalPlayerDirection(game.player.direction))
				{
				case PlayerDirection::Up: npc.knockbackY = -1.0f; break;
				case PlayerDirection::Down: npc.knockbackY = 1.0f; break;
				case PlayerDirection::Left: npc.knockbackX = -1.0f; break;
				case PlayerDirection::Right: npc.knockbackX = 1.0f; break;
				default: break;
				}
			}
#ifdef _DEBUG
			std::printf("[Combat] NPC '%s' received %d damage; health: %s\n", npc.id.c_str(),
				npc.lastDamage, npc.infiniteHealth ? "infinite" : std::to_string(npc.health).c_str());
#endif
		}
}
