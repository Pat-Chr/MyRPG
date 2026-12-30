#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
#include <utility>
#include <set>

#include "Combat.h"
#include "GameTypes.h"

inline bool IsNpcPositionBlocked(const GameState& game, const MapObject& npc, float x, float y);

inline constexpr float EnemyDetectionRadius = 240.0f;
inline constexpr float EnemyProximityRadius = EnemyDetectionRadius * 0.25f;
inline constexpr float EnemyVisionHalfAngle = 50.0f * std::numbers::pi_v<float> / 180.0f;
inline constexpr float EnemyAttackRange = 40.0f;
inline constexpr float EnemyAttackRangeTolerance = 0.001f;
inline constexpr float EnemyChaseSpeed = 180.0f;
inline constexpr float EnemyAggroLossRadius = EnemyDetectionRadius * 3.0f;
inline constexpr float EnemyAggroLossDelay = 10.0f;
inline constexpr float EnemyDetectionDelay = 1.0f;
inline constexpr float EnemyImmediateMarkerDuration = 0.5f;
inline constexpr float EnemyReturnSpeed = 90.0f;
inline constexpr int EnemyAttackDamage = 10;
inline constexpr float WallGridCellSize = 64.0f;
inline constexpr float WallGridSearchRadius = EnemyDetectionRadius * 2.0f;

inline bool IsActiveEnemy(const MapObject& npc)
{
	return npc.type == MapObjectType::Npc && npc.enemy && !npc.passive && IsNpcAlive(npc) && !IsStationaryNpc(npc);
}

inline std::pair<float, float> EnemyFacingVector(PlayerDirection direction)
{
	switch (CardinalPlayerDirection(direction))
	{
	case PlayerDirection::Up: return { 0.0f, -1.0f };
	case PlayerDirection::Left: return { -1.0f, 0.0f };
	case PlayerDirection::Right: return { 1.0f, 0.0f };
	default: return { 0.0f, 1.0f };
	}
}

struct WallSightHit
{
	bool blocked = false;
	double fraction = 1.0;
};

// Spatial grid for wall lookup optimization
struct WallGrid
{
	std::set<std::pair<int, int>> cells;
};

inline WallGrid BuildWallGrid(const std::vector<WalkingCell>& walls)
{
	WallGrid grid;
	for (const WalkingCell& cell : walls)
	{
		int gridX = static_cast<int>(std::floor(cell.x / WallGridCellSize));
		int gridY = static_cast<int>(std::floor(cell.y / WallGridCellSize));
		grid.cells.emplace(gridX, gridY);
	}
	return grid;
}

// A wall blocks even when the sight segment touches its edge or a corner.
inline WallSightHit TraceWallSight(const WallGrid& wallGrid, double x, double y, double dx, double dy)
{
	WallSightHit result;
	const double endX = x + dx, endY = y + dy;
	const double searchRadius = WallGridSearchRadius;
	const int minGridX = static_cast<int>(std::floor((x - searchRadius) / WallGridCellSize));
	const int maxGridX = static_cast<int>(std::ceil((x + searchRadius) / WallGridCellSize));
	const int minGridY = static_cast<int>(std::floor((y - searchRadius) / WallGridCellSize));
	const int maxGridY = static_cast<int>(std::ceil((y + searchRadius) / WallGridCellSize));

	for (int gridX = minGridX; gridX <= maxGridX; ++gridX)
	{
		for (int gridY = minGridY; gridY <= maxGridY; ++gridY)
		{
			const auto cell = wallGrid.cells.find({ gridX, gridY });
			if (cell == wallGrid.cells.end()) continue;

			const double left = static_cast<double>(cell->first) * WallGridCellSize;
			const double top = static_cast<double>(cell->second) * WallGridCellSize;
			const double right = left + WallGridCellSize, bottom = top + WallGridCellSize;
			if ((std::max)(x, endX) < left || (std::min)(x, endX) > right ||
				(std::max)(y, endY) < top || (std::min)(y, endY) > bottom) continue;
			double entry = 0.0, exit = result.fraction;
			const auto clip = [&](double origin, double direction, double low, double high)
			{
				if (direction == 0.0) return origin >= low && origin <= high;
				double first = (low - origin) / direction, last = (high - origin) / direction;
				if (first > last) std::swap(first, last);
				entry = (std::max)(entry, first);
				exit = (std::min)(exit, last);
				return entry <= exit;
			};
			if (clip(x, dx, left, right) && clip(y, dy, top, bottom))
			{
				result.blocked = true;
				result.fraction = entry;
			}
		}
	}
	return result;
}

inline bool IsPlayerInEnemyVision(const Player& player, const MapObject& npc, const MapData& map)
{
	const float dx = player.x - npc.x, dy = player.y - npc.y;
	const float distance = std::hypot(dx, dy);
	if (distance > EnemyDetectionRadius) return false;
	if (distance > EnemyProximityRadius)
	{
		const auto [forwardX, forwardY] = EnemyFacingVector(npc.npcDirection);
		if (dx * forwardX + dy * forwardY < distance * std::cos(EnemyVisionHalfAngle)) return false;
	}
	static WallGrid wallGridCache;
	wallGridCache = BuildWallGrid(map.wallCells);
	return !TraceWallSight(wallGridCache, npc.x, npc.y, dx, dy).blocked;
}

inline void SetEnemyMoving(MapObject& npc, bool moving)
{
	if (npc.npcMoving != moving) npc.npcAnimationTime = 0.0;
	npc.npcMoving = moving;
}

inline bool IsEnemyMeleePathBlocked(const GameState& game, const MapObject& npc, float dx, float dy, float distance)
{
	const float largestOffset = (std::max)(std::abs(dx), std::abs(dy));
	if (largestOffset <= Player::hitboxSize) return false;
	// Stop before the square hitboxes touch, including along diagonal approaches.
	const float gap = distance * (1.0f - Player::hitboxSize / largestOffset);
	for (float travel = 4.0f; travel < gap; travel += 4.0f)
		if (IsNpcPositionBlocked(game, npc, npc.x + dx / distance * travel, npc.y + dy / distance * travel))
			return true;
	return false;
}

inline void UpdateEnemyReturn(GameState& game, MapObject& npc, float deltaTime)
{
	float remaining = EnemyReturnSpeed * deltaTime;
	bool moved = false;
	while (!npc.npcReturnPath.empty() && remaining > 0.0f)
	{
		const auto [targetX, targetY] = npc.npcReturnPath.back();
		const float dx = targetX - npc.x, dy = targetY - npc.y;
		const float distance = std::hypot(dx, dy);
		if (distance <= 0.001f)
		{
			npc.npcReturnPath.pop_back();
			continue;
		}
		const float travel = (std::min)({ distance, remaining, 8.0f });
		const float nextX = npc.x + dx / distance * travel;
		const float nextY = npc.y + dy / distance * travel;
		if (IsNpcPositionBlocked(game, npc, nextX, nextY)) break;
		npc.npcDirection = std::abs(dx) > std::abs(dy)
			? (dx < 0.0f ? PlayerDirection::Left : PlayerDirection::Right)
			: (dy < 0.0f ? PlayerDirection::Up : PlayerDirection::Down);
		npc.x = nextX;
		npc.y = nextY;
		remaining -= travel;
		moved = true;
		if (travel >= distance) npc.npcReturnPath.pop_back();
	}
	SetEnemyMoving(npc, moved);
	if (npc.npcReturnPath.empty())
	{
		npc.npcReturning = false;
		SetEnemyMoving(npc, false);
		npc.npcWalkWait = 2.0f;
	}
}

// Returns true while pursuing, attacking, or returning to the patrol area.
inline bool UpdateEnemyAI(GameState& game, MapObject& npc, float deltaTime, float elapsedBeforeUpdate = 0.0f)
{
	if (!IsActiveEnemy(npc))
	{
		npc.npcAggro = false;
		npc.npcAggroOutOfRangeElapsed = 0.0f;
		npc.npcDetectionRemaining = 0.0f;
		npc.npcDetectionMarkerRemaining = 0.0f;
		npc.npcReturning = false;
		npc.npcReturnPath.clear();
		npc.npcAttacking = false;
		npc.npcAttackElapsed = 0.0f;
		return false;
	}
	if (npc.npcReturning)
	{
		if (deltaTime > 0.0f) UpdateEnemyReturn(game, npc, deltaTime);
		return true;
	}
	const float dx = game.player.x - npc.x, dy = game.player.y - npc.y;
	const float distance = std::hypot(dx, dy);
	if (!npc.npcAggro)
	{
		if (!IsPlayerInEnemyVision(game.player, npc, game.activeMap))
		{
			if (npc.npcDetectionRemaining > 0.0f)
			{
				npc.npcDetectionRemaining = 0.0f;
				npc.npcWalkWait = 2.0f;
				return true;
			}
			return false;
		}
		if (deltaTime <= 0.0f) return true;
		if (distance <= EnemyProximityRadius)
		{
			npc.npcDetectionRemaining = 0.0f;
			npc.npcDetectionMarkerRemaining = EnemyImmediateMarkerDuration;
		}
		else
		{
			if (npc.npcDetectionRemaining <= 0.0f)
			{
				npc.npcDetectionRemaining = EnemyDetectionDelay;
				SetEnemyMoving(npc, false);
				return true;
			}
			const float warningTime = (std::min)(deltaTime, npc.npcDetectionRemaining);
			npc.npcDetectionRemaining -= warningTime;
			deltaTime -= warningTime;
			if (npc.npcDetectionRemaining > 0.0f) return true;
		}
		npc.npcAggro = true;
		npc.npcAggroOutOfRangeElapsed = 0.0f;
		npc.npcReturnPath.clear();
	}
	if (deltaTime <= 0.0f) return true;
	if (distance > EnemyAggroLossRadius)
		npc.npcAggroOutOfRangeElapsed = (std::min)(EnemyAggroLossDelay, npc.npcAggroOutOfRangeElapsed + deltaTime);
	else
		npc.npcAggroOutOfRangeElapsed = 0.0f;
	if (npc.npcAggroOutOfRangeElapsed >= EnemyAggroLossDelay)
	{
		npc.npcAggro = false;
		npc.npcAttacking = false;
		npc.npcAttackElapsed = 0.0f;
		npc.npcReturning = true;
		SetEnemyMoving(npc, false);
		return true;
	}

	const NpcAnimations* animations = GetNpcAnimations(npc.spritePath);
	static WallGrid wallGridCache;
	wallGridCache = BuildWallGrid(game.activeMap.wallCells);
	if (npc.npcAttacking)
	{
		SetEnemyMoving(npc, false);
		const auto& clip = (*animations)[NpcAttackClip + static_cast<std::size_t>(npc.npcDirection)];
		const float previousElapsed = npc.npcAttackElapsed;
		const float duration = clip->frameDuration * static_cast<float>(clip->frames.size());
		npc.npcAttackElapsed += deltaTime;
		if (previousElapsed < duration * 0.5f && npc.npcAttackElapsed >= duration * 0.5f)
		{
			const auto [forwardX, forwardY] = EnemyFacingVector(npc.npcDirection);
			const float forward = dx * forwardX + dy * forwardY;
			const float side = std::abs(dx * forwardY - dy * forwardX);
			const bool blocked = TraceWallSight(wallGridCache, npc.x, npc.y, dx, dy).blocked ||
				IsEnemyMeleePathBlocked(game, npc, dx, dy, distance);
			if (!blocked && distance <= EnemyAttackRange + EnemyAttackRangeTolerance && forward > 0.0f && side < Player::hitboxSize * 1.5f)
			{
				static std::mt19937 random(std::random_device{}());
				const float hitTime = elapsedBeforeUpdate + duration * 0.5f - previousElapsed;
				const bool playerBlocked = std::bernoulli_distribution(game.player.BlockChanceAt(hitTime))(random);
				ApplyPlayerHit(game, EnemyAttackDamage, npc.npcDirection, playerBlocked);
				++game.enemyHits;
			}
		}
		if (npc.npcAttackElapsed < duration) return true;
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
	if (distance <= EnemyAttackRange + EnemyAttackRangeTolerance)
	{
		SetEnemyMoving(npc, false);
		const bool blocked = IsEnemyMeleePathBlocked(game, npc, dx, dy, distance);
		if (npc.attackStunRemaining <= 0.0f && !blocked && animations && (*animations)[NpcAttackClip + static_cast<std::size_t>(direction)])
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
			npc.npcReturnPath.emplace_back(npc.x, npc.y);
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
				npc.npcReturnPath.emplace_back(npc.x, npc.y);
				npc.x += stepX;
				slid = true;
			}
			if (stepY != 0.0f && !IsNpcPositionBlocked(game, npc, npc.x, npc.y + stepY))
			{
				npc.npcReturnPath.emplace_back(npc.x, npc.y);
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
