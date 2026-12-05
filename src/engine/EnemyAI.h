#pragma once

#include <algorithm>
#include <cmath>

#include "Combat.h"
#include "GameTypes.h"

inline bool IsNpcPositionBlocked(const GameState& game, const MapObject& npc, float x, float y);

inline constexpr float EnemyDetectionRadius = 240.0f;
inline constexpr float EnemyAttackRange = 40.0f;
inline constexpr float EnemyChaseSpeed = 180.0f;

inline void SetEnemyMoving(MapObject& npc, bool moving)
{
	if (npc.npcMoving != moving) npc.npcAnimationTime = 0.0;
	npc.npcMoving = moving;
}

// Returns true while pursuing or attacking, overriding the ordinary walking area.
inline bool UpdateEnemyAI(GameState& game, MapObject& npc, float deltaTime)
{
	if (!npc.enemy || npc.passive || !IsNpcAlive(npc) || IsStationaryNpc(npc))
	{
		npc.npcAggro = false;
		npc.npcAttacking = false;
		npc.npcAttackElapsed = 0.0f;
		return false;
	}
	const float dx = game.player.x - npc.x, dy = game.player.y - npc.y;
	const float distance = std::hypot(dx, dy);
	if (!npc.npcAggro && distance > EnemyDetectionRadius) return false;
	npc.npcAggro = true;
	if (deltaTime <= 0.0f) return true;

	const NpcAnimations* animations = GetNpcAnimations(npc.spritePath);
	if (npc.npcAttacking)
	{
		SetEnemyMoving(npc, false);
		const auto& clip = (*animations)[NpcAttackClip + static_cast<std::size_t>(npc.npcDirection)];
		npc.npcAttackElapsed += deltaTime;
		if (npc.npcAttackElapsed < clip->frameDuration * static_cast<float>(clip->frames.size())) return true;
		npc.npcAttacking = false;
		npc.npcAttackElapsed = 0.0f;
		npc.npcAnimationTime = 0.0;
	}

	const PlayerDirection direction = std::abs(dx) > std::abs(dy)
		? (dx < 0.0f ? PlayerDirection::Left : PlayerDirection::Right)
		: (dy < 0.0f ? PlayerDirection::Up : PlayerDirection::Down);
	if (npc.npcDirection != direction)
	{
		npc.npcDirection = direction;
		npc.npcAnimationTime = 0.0;
	}
	if (distance <= EnemyAttackRange)
	{
		SetEnemyMoving(npc, false);
		// Test the gap with the existing collision box, stopping before the player's box.
		bool blocked = false;
		for (float travel = 4.0f; travel < distance - Player::hitboxSize; travel += 4.0f)
			if (IsNpcPositionBlocked(game, npc, npc.x + dx / distance * travel, npc.y + dy / distance * travel))
			{
				blocked = true;
				break;
			}
		if (!blocked && animations && (*animations)[NpcAttackClip + static_cast<std::size_t>(direction)])
		{
			npc.npcAttacking = true;
			npc.npcAttackElapsed = 0.0f;
			npc.npcAnimationTime = 0.0;
		}
		return true;
	}

	const float travel = (std::min)(distance - EnemyAttackRange, EnemyChaseSpeed * deltaTime);
	const int steps = (std::max)(1, static_cast<int>(std::ceil(travel / 8.0f)));
	const float stepX = dx / distance * travel / steps, stepY = dy / distance * travel / steps;
	bool moved = false;
	for (int i = 0; i < steps; ++i)
	{
		if (!IsNpcPositionBlocked(game, npc, npc.x + stepX, npc.y + stepY))
		{
			npc.x += stepX;
			npc.y += stepY;
			moved = true;
		}
		else
		{
			// Slide along obstacles without crossing walls or the player's hitbox.
			bool slid = false;
			if (stepX != 0.0f && !IsNpcPositionBlocked(game, npc, npc.x + stepX, npc.y))
			{
				npc.x += stepX;
				slid = true;
			}
			if (stepY != 0.0f && !IsNpcPositionBlocked(game, npc, npc.x, npc.y + stepY))
			{
				npc.y += stepY;
				slid = true;
			}
			moved = moved || slid;
			if (!slid) break;
		}
	}
	SetEnemyMoving(npc, moved);
	return true;
}
