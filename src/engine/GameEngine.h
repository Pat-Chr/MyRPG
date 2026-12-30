#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include "AnimationLoader.h"
#include "EnemyAI.h"
#include "GameTypes.h"
#include "Inventory.h"
#include "MagicEffectRegistry.h"
#include "MapLoader.h"

// Checks whether the player's collision box overlaps a trigger area.
inline bool IsPlayerOverlappingTrigger(const TriggerZone& trigger, float playerX, float playerY)
{
    constexpr float playerHalfSize = Player::hitboxSize * 0.5f;
    const float hitboxCenterY = Player::HitboxCenterY(playerY);
    return trigger.width > 0.0f && trigger.height > 0.0f &&
        playerX + playerHalfSize > trigger.x && playerX - playerHalfSize < trigger.x + trigger.width &&
        hitboxCenterY + playerHalfSize > trigger.y && hitboxCenterY - playerHalfSize < trigger.y + trigger.height;
}

// Checks whether a map-transition animation is running.
// While a map transition is active, player actions and trigger evaluation are disabled.
inline bool IsMapTransitionActive(const GameState& game)
{
    return game.mapTransition.phase != MapTransitionPhase::None;
}

// Derives a target map filename from a Load event.
inline bool TryResolveMapTransitionTarget(const std::string& eventName, std::string& outMapPath)
{
    constexpr const char* prefix = "Load_";
    if (!eventName.starts_with(prefix))
    {
        return false;
    }

    const std::string mapName = eventName.substr(5);
    if (mapName.empty() || mapName.find_first_of("\\/:*?\"<>|") != std::string::npos)
    {
        std::cerr << "Invalid map transition event: " << eventName << '\n';
        return false;
    }

    outMapPath = "Assets/Maps/" + mapName + ".map";
    return true;
}

// Resolves an effect from its shader name, for example "magic_fire".
inline bool TryResolveMagicEffect(const std::string& eventName, MagicEffectType& outType)
{
    constexpr const char* prefix = "magic_";
    if (eventName.starts_with(prefix))
    {
        const std::string id = eventName.substr(6);
        if (FindMagicEffectDefinition(id) != nullptr)
        {
            outType = id;
            return true;
        }
    }

    constexpr const char* legacyPrefix = "Effect_";
    if (eventName == "Effect_Magic" && FindMagicEffectDefinition("sparkle") != nullptr)
    {
        outType = "sparkle";
        return true;
    }
    if (eventName.starts_with(legacyPrefix))
    {
        std::string id = eventName.substr(7);
        std::transform(id.begin(), id.end(), id.begin(), [](unsigned char character)
        {
            return static_cast<char>(std::tolower(character));
        });
        if (FindMagicEffectDefinition(id) != nullptr)
        {
            outType = std::move(id);
            return true;
        }
    }

    return false;
}

// Starts fading out the scene. The map and player position change only at the black frame.
// An active transition is not replaced.
inline void BeginMapTransition(GameState& game, 
                               std::string targetMapPath, 
                               float targetPlayerX, 
                               float targetPlayerY)
{
    if (IsMapTransitionActive(game))
    {
        return;
    }

    #ifdef _DEBUG
    std::cout << "[Map] Transition requested to '" << targetMapPath << "' at spawn ("
        << targetPlayerX << ", " << targetPlayerY << ").\n";
#endif
    game.player.attacking = false;
    game.player.kneeling = false;
    game.player.kneelElapsed = 0.0f;
    game.player.hitRemaining = 0.0f;
    game.player.hitFlashRemaining = 0.0f;
    game.mapTransition.phase = MapTransitionPhase::FadeOut;
    game.mapTransition.timer = 0.0f;
    game.mapTransition.targetMapPath = std::move(targetMapPath);
    game.mapTransition.targetPlayerX = targetPlayerX;
    game.mapTransition.targetPlayerY = targetPlayerY;
}

// Starts a new camera shake, replacing any previous shake parameters.
inline void StartCameraShake(CameraShakeState& shake, float intensity, float duration)
{
    shake = CameraShakeState{};
    shake.intensity = intensity;
    shake.duration = duration;
}

inline void StartConfiguredMagicEffect(GameState& game, const MagicEffectType& effect, float x, float y)
{
    StartMagicEffect(game.magicEffects, effect, x, y);
    const MagicEffectDefinition* definition = FindMagicEffectDefinition(effect);
    if (definition && definition->screenShake) StartCameraShake(game.cameraShake, 8.0f, 0.32f);
}

// Advances the shake and applies a decaying oscillation until its duration expires.
inline void UpdateCameraShake(CameraShakeState& shake, float deltaTime)
{
    if (shake.intensity <= 0.0f || shake.duration <= 0.0f)
    {
        return;
    }

    shake.elapsed += deltaTime;
    if (shake.elapsed >= shake.duration)
    {
        shake = CameraShakeState{};
        return;
    }

    const float progress = shake.elapsed / shake.duration;
    const float envelope = 1.0f - progress;
    shake.offsetX = std::sin(shake.elapsed * 75.0f) * shake.intensity * envelope;
    shake.offsetY = std::sin(shake.elapsed * 91.0f) * shake.intensity * 0.75f * envelope;
}

// Loads the target map between fade phases. If loading fails, the old map fades back in.
inline void UpdateMapTransition(GameState& game, float deltaTime)
{
    if (!IsMapTransitionActive(game))
    {
        return;
    }

    game.mapTransition.timer += deltaTime;
    if (game.mapTransition.timer < game.mapTransition.duration)
    {
        return;
    }

    if (game.mapTransition.phase == MapTransitionPhase::FadeOut)
    {
        MapData nextMap;
        if (TryLoadMapFromFile(game.mapTransition.targetMapPath, nextMap))
        {
            game.activeMap = std::move(nextMap);
            game.activeMapPath = game.mapTransition.targetMapPath;
            game.player.x = game.mapTransition.targetPlayerX;
            game.player.y = game.mapTransition.targetPlayerY;
            game.weather = WeatherState{ game.activeMap.defaultWeather };
            ClearMagicEffects(game.magicEffects);
            ClearMagicEffects(game.healingEffect);
            game.healingPauseRemaining = 0.0f;
            game.damageNumbers.clear();
            game.lootDrops.clear();
            game.coinPickupNotices.clear();
            game.itemPickupNotices.clear();
            game.player.blockNoticeRemaining = 0.0f;
            game.cameraShake = CameraShakeState{};
            game.lastTriggeredEvent = "MapLoaded: " + game.activeMap.id;
        }
        else
        {
            std::cerr << "Failed to load map: " << game.mapTransition.targetMapPath << '\n';
            game.lastTriggeredEvent = "MapLoadFailed: " + game.mapTransition.targetMapPath;
        }

        game.mapTransition.phase = MapTransitionPhase::FadeIn;
        game.mapTransition.timer = 0.0f;
        return;
    }

    game.mapTransition.phase = MapTransitionPhase::None;
    game.mapTransition.timer = 0.0f;
    game.mapTransition.targetMapPath.clear();
}

// Pauses player input and stores the facing direction while a monologue is active.
inline void BeginPlayerMonologue(GameState& game)
{
    if (game.monologueOriginalDirection) return;
    game.monologueOriginalDirection = game.player.direction;
    game.player.direction = PlayerDirection::Down;
    game.player.moving = false;
    game.player.attacking = false;
    game.input = InputState{};
}

// Restores the player's saved facing direction and clears monologue input state.
inline void EndPlayerMonologue(GameState& game)
{
    if (!game.monologueOriginalDirection) return;
    game.player.direction = *game.monologueOriginalDirection;
    game.monologueOriginalDirection.reset();
    game.player.moving = false;
    game.input = InputState{};
}

// Fires events on entry, not while the player remains inside the zone.
// Trigger checks are skipped during an active map transition.
inline void UpdateTriggers(GameState& game)
{
    if (IsMapTransitionActive(game) || !game.pendingMonologue.empty() || game.monologueOriginalDirection)
    {
        return;
    }

    constexpr float shakeIntensity = 8.0f;
    constexpr float shakeDuration = 0.32f;

    for (TriggerZone& trigger : game.activeMap.triggers)
    {
        const bool isInside = IsPlayerOverlappingTrigger(trigger, game.player.x, game.player.y);

        if (isInside && !trigger.isPlayerInside && trigger.eventName != NoTriggerEvent)
        {
#ifdef _DEBUG
            std::cout << "[Trigger] Map '" << game.activeMap.id << "', trigger '" << trigger.id
                << "' activated event '" << trigger.eventName << "' at ("
                << game.player.x << ", " << game.player.y << ").\n";
#endif
            game.lastTriggeredEvent = trigger.eventName;

            if (trigger.eventName == DialogueTriggerEvent)
            {
                game.pendingMonologue = trigger.id;
                trigger.isPlayerInside = true;
                return;
            }

            if (trigger.eventName.starts_with("weather_"))
            {
                std::string weather;
                if (TryParseWeather(trigger.eventName.substr(8), weather))
                {
                    SetWeather(game.weather, weather);
                }
                else
                {
                    std::cerr << "Invalid weather event: " << trigger.eventName << '\n';
                }
            }

            if (trigger.eventName == "screen_shake")
            {
                StartCameraShake(game.cameraShake, shakeIntensity, shakeDuration);
            }

            MagicEffectType magicEffect;
            if (TryResolveMagicEffect(trigger.eventName, magicEffect))
            {
#ifdef _DEBUG
                std::cout << "[Magic] Starting effect '" << magicEffect << "' at ("
                    << game.player.x << ", " << game.player.y << ").\n";
#endif
                StartConfiguredMagicEffect(game, magicEffect, game.player.x, game.player.y);
            }

            std::string targetMapPath;
            if (TryResolveMapTransitionTarget(trigger.eventName, targetMapPath))
            {
                BeginMapTransition(game, std::move(targetMapPath), trigger.spawnX, trigger.spawnY);
                trigger.isPlayerInside = true;
                return;
            }
        }

        trigger.isPlayerInside = isInside;
    }
}

// Initializes the game engine with a simple fallback map.
// Used when no map can be loaded or as the initial state.
// Creates a basic ground field, a test rock, and a trigger area.
inline void InitializeFallbackMap(GameState& game)
{
    game.activeMap.id = "fallback_map";
    game.activeMap.defaultGroundPath = "Assets/Sprites/Environment/Town1/Town1.png";
    game.activeMap.defaultGroundTile = GroundTile{ 0, 0, 128, 128 };
    game.activeMap.defaultWeather = "none";
    game.activeMap.objects.clear();
    game.activeMap.triggers.clear();

    game.activeMap.objects.push_back(MapObject{
        "fallback_rock",
        MapObjectType::Scenery,
        64.0f,
        64.0f,
        "Assets/Sprites/Environment/Town1/Town1.png",
        true,
        true, 768, 384, 128, 128
    });

    game.activeMap.triggers.push_back(TriggerZone{
        "fallback_trigger",
        -64.0f,
        -64.0f,
        128.0f,
        128.0f,
        "FallbackTrigger",
        false
    });
}

// Initializes the game state with the start map, or the fallback map if loading fails.
inline void InitializeGameState(GameState& game)
{
    game.player.x = 1152.0f;
    game.player.y = 576.0f;
    game.player.health = Player::maxHealth;
    game.player.coins = 0;
    game.inventory.clear();
    game.player.direction = PlayerDirection::Down;
    game.player.moving = false;
    game.player.attacking = false;
    game.player.attackElapsed = 0.0f;
    game.player.kneeling = false;
    game.player.kneelElapsed = 0.0f;
    game.player.hitRemaining = 0.0f;
    game.player.hitFlashRemaining = 0.0f;
    game.player.blockNoticeRemaining = 0.0f;
    game.player.sparkleRemaining = 0.0f;
    game.healthWarningTime = 0.0f;
    game.lastTriggeredEvent.clear();
    game.pendingMonologue.clear();
    game.monologueOriginalDirection.reset();
    ClearMagicEffects(game.magicEffects);
    ClearMagicEffects(game.healingEffect);
    game.healingPauseRemaining = 0.0f;
    game.damageNumbers.clear();
    game.lootDrops.clear();
    game.coinPickupNotices.clear();
    game.itemPickupNotices.clear();
    game.cameraShake = CameraShakeState{};

    constexpr const char* startMapPath = "Assets/Maps/Town1.map";
    if (!TryLoadMapFromFile(startMapPath, game.activeMap))
    {
        InitializeFallbackMap(game);
        game.player.x = 0.0f;
        game.player.y = 0.0f;
        game.activeMapPath.clear();
    }
    else
    {
        game.activeMapPath = startMapPath;
    }
    game.weather = WeatherState{ game.activeMap.defaultWeather };
}

// Sets the player's movement state from keyboard input.
// Sets the direction flags (up, down, left, right) used by movement calculation.
inline void SetMovementState(InputState& input, bool up, bool down, bool left, bool right)
{
    input.up = up;
    input.down = down;
    input.left = left;
    input.right = right;
}

// Tests overlap between the player's collision box and an object's collision bounds.
inline bool IsCharacterOverlappingObject(float x, float y, const MapObject& object)
{
    constexpr float characterHalfSize = Player::hitboxSize * 0.5f;
    const float objectHalfSize = object.type == MapObjectType::Npc ? characterHalfSize : 32.0f;
    const float objectCenterY = object.type == MapObjectType::Npc ? Player::HitboxCenterY(object.y) : object.y;
    return std::abs(x - object.x) < characterHalfSize + objectHalfSize &&
        std::abs(Player::HitboxCenterY(y) - objectCenterY) < characterHalfSize + objectHalfSize;
}

// Checks whether a solid object currently blocks the player's collision box.
inline bool IsObjectBlockingPlayer(const MapObject& object, float playerX, float playerY)
{
    return object.solid && (object.type != MapObjectType::Npc || IsNpcAlive(object)) &&
        IsCharacterOverlappingObject(playerX, playerY, object);
}

// Checks whether the player's hitbox overlaps any invisible wall cell at a position.
inline bool IsWallBlockingPosition(const MapData& map, float x, float y)
{
    constexpr float half = Player::hitboxSize * 0.5f;
    const float centerY = Player::HitboxCenterY(y);
    for (const WalkingCell& cell : map.wallCells)
    {
        const float left = cell.x * WallCellSize, top = cell.y * WallCellSize;
        if (x + half > left && x - half < left + WallCellSize &&
            centerY + half > top && centerY - half < top + WallCellSize) return true;
    }
    return false;
}

// Sweeps the player's hitbox between two positions to detect crossed wall cells.
inline bool IsWallBlockingMovement(const MapData& map, float fromX, float fromY, float toX, float toY)
{
    constexpr float half = Player::hitboxSize * 0.5f;
    const float fromCenterY = Player::HitboxCenterY(fromY), toCenterY = Player::HitboxCenterY(toY);
    for (const WalkingCell& cell : map.wallCells)
    {
        const float left = cell.x * WallCellSize, top = cell.y * WallCellSize;
        const bool startsInside = fromX + half > left && fromX - half < left + WallCellSize &&
            fromCenterY + half > top && fromCenterY - half < top + WallCellSize;
        if (!startsInside && (std::max)(fromX, toX) + half > left && (std::min)(fromX, toX) - half < left + WallCellSize &&
            (std::max)(fromCenterY, toCenterY) + half > top && (std::min)(fromCenterY, toCenterY) - half < top + WallCellSize) return true;
    }
    return false;
}

inline bool IsLootDropBlockingMovement(const GameState& game, float fromX, float fromY, float toX, float toY)
{
    constexpr float half = Player::hitboxSize * 0.5f;
    const float startY = Player::HitboxCenterY(fromY), endY = Player::HitboxCenterY(toY);
    for (const LootDrop& drop : game.lootDrops)
    {
        const float dx = fromX - drop.x, dy = startY - drop.y;
        const float moveX = toX - fromX, moveY = endY - startY;
        const float dropHalfWidth = drop.type == LootType::Bag ? 32.0f : LootDrop::halfWidth;
        const float dropHalfHeight = drop.type == LootType::Bag ? 32.0f : LootDrop::halfHeight;
        const float limitX = half + dropHalfWidth, limitY = half + dropHalfHeight;
        if (std::abs(dx) < limitX && std::abs(dy) < limitY)
        {
            if (dx * moveX + dy * moveY < 0.0f) return true;
            continue;
        }
        float entry = 0.0f, exit = 1.0f;
        const auto intersectsAxis = [&](float offset, float movement, float limit)
        {
            if (movement == 0.0f) return std::abs(offset) < limit;
            const float a = (-limit - offset) / movement, b = (limit - offset) / movement;
            entry = (std::max)(entry, (std::min)(a, b));
            exit = (std::min)(exit, (std::max)(a, b));
            return entry < exit;
        };
        if (intersectsAxis(dx, moveX, limitX) && intersectsAxis(dy, moveY, limitY)) return true;
    }
    return false;
}

// Checks overlapping collision boxes and invisible wall cells.
inline bool IsSolidObjectBlockingPosition(const GameState& game, float playerX, float playerY)
{
    if (IsWallBlockingPosition(game.activeMap, playerX, playerY)) return true;
    for (const MapObject& object : game.activeMap.objects)
        if (IsObjectBlockingPlayer(object, playerX, playerY)) return true;
    return false;
}

// Checks whether a candidate NPC position overlaps walls, solids, or the player.
inline bool IsNpcPositionBlocked(const GameState& game, const MapObject& npc, float x, float y);

// Resolves restored player-position overlaps by relocating blocking NPCs to distinct walking cells.
inline bool TryResolvePlayerPositionCollisions(GameState& restored, const std::string& mapPath,
    float x, float y, std::string& error)
{
    restored.player.x = x;
    restored.player.y = y;
    if (IsWallBlockingPosition(restored.activeMap, x, y))
    {
        error = "Die gespeicherte Spielerposition liegt in einem Hindernis.";
        return false;
    }
    std::vector<std::size_t> blockingNpcs;
    for (std::size_t i = 0; i < restored.activeMap.objects.size(); ++i)
    {
        const MapObject& object = restored.activeMap.objects[i];
        if (!IsObjectBlockingPlayer(object, x, y)) continue;
        if (object.type != MapObjectType::Npc)
        {
            error = "Die gespeicherte Spielerposition liegt in einem Hindernis.";
            return false;
        }
        blockingNpcs.push_back(i);
    }

    // Assign all affected NPCs together so none steals another NPC's only available position.
    for (std::size_t index : blockingNpcs) restored.activeMap.objects[index].solid = false;
    using CellKey = std::pair<int, int>;
    std::vector<std::vector<CellKey>> candidates(blockingNpcs.size());
    for (std::size_t i = 0; i < blockingNpcs.size(); ++i)
    {
        const MapObject& npc = restored.activeMap.objects[blockingNpcs[i]];
        if (npc.walkingCells.empty())
        {
            error = "Der NPC '" + npc.id + "' blockiert die gespeicherte Spielerposition. In der geladenen Karte " +
                mapPath + " sind für diesen NPC keine Walking-Area-Felder gespeichert.";
            return false;
        }
        for (const WalkingCell& cell : npc.walkingCells)
        {
            if (std::floor(npc.x / 64.0f) == cell.x && std::floor(npc.y / 64.0f) == cell.y) continue;
            const float targetX = cell.x * 64.0f + 32.0f, targetY = cell.y * 64.0f + 32.0f;
            if (!IsNpcPositionBlocked(restored, npc, targetX, targetY)) candidates[i].emplace_back(cell.x, cell.y);
        }
        if (candidates[i].empty())
        {
            error = "Der NPC '" + npc.id + "' blockiert die gespeicherte Spielerposition. Seine " +
                std::to_string(npc.walkingCells.size()) + " Walking-Area-Felder in " + mapPath +
                " bieten kein freies anderes Feld; das aktuelle Feld und von Spieler oder soliden Objekten blockierte Felder scheiden aus.";
            return false;
        }
        std::sort(candidates[i].begin(), candidates[i].end(), [&](CellKey a, CellKey b) {
            const double ax = a.first * 64.0 + 32.0 - npc.x, ay = a.second * 64.0 + 32.0 - npc.y;
            const double bx = b.first * 64.0 + 32.0 - npc.x, by = b.second * 64.0 + 32.0 - npc.y;
            return ax * ax + ay * ay < bx * bx + by * by;
        });
    }
    std::map<CellKey, std::size_t> assignments;
    auto assign = [&](auto&& self, std::size_t npc, std::set<CellKey>& visited) -> bool {
        for (const CellKey& cell : candidates[npc])
        {
            if (!visited.insert(cell).second) continue;
            const auto occupied = assignments.find(cell);
            if (occupied == assignments.end() || self(self, occupied->second, visited))
            {
                assignments[cell] = npc;
                return true;
            }
        }
        return false;
    };
    for (std::size_t i = 0; i < blockingNpcs.size(); ++i)
    {
        std::set<CellKey> visited;
        if (!assign(assign, i, visited))
        {
            error = "Die gespeicherte Spielerposition wird von mehreren NPCs blockiert. Für NPC '" +
                restored.activeMap.objects[blockingNpcs[i]].id + "' und die anderen NPCs stehen in " + mapPath +
                " nicht genug unterschiedliche freie Walking-Area-Felder zur Verfuegung.";
            return false;
        }
    }
    for (const auto& [cell, index] : assignments)
    {
        MapObject& npc = restored.activeMap.objects[blockingNpcs[index]];
        npc.x = cell.first * 64.0f + 32.0f;
        npc.y = cell.second * 64.0f + 32.0f;
        npc.solid = true;
    }

    for (TriggerZone& trigger : restored.activeMap.triggers)
        trigger.isPlayerInside = IsPlayerOverlappingTrigger(trigger, x, y);
    return true;
}

// Loads a saved map and position into a temporary state before replacing the current game state.
inline bool TryRestorePlayerPosition(GameState& game, const std::string& mapPath, float x, float y, std::string& error)
{
    GameState restored{};
    if (!TryLoadMapFromFile(mapPath, restored.activeMap))
    {
        error = "Die gespeicherte Karte konnte nicht geladen werden: " + mapPath;
        return false;
    }
    if (!TryResolvePlayerPositionCollisions(restored, mapPath, x, y, error)) return false;
    restored.activeMapPath = mapPath;
    restored.weather = WeatherState{ restored.activeMap.defaultWeather };
    game = std::move(restored);
    return true;
}

// Starts the directional kneel pose when gameplay is active and its clip is available.
inline bool StartPlayerKneel(GameState& game)
{
    if (IsMapTransitionActive(game) || game.player.attacking || game.player.hitRemaining > 0.0f ||
        !game.pendingMonologue.empty() || game.monologueOriginalDirection) return false;
    const PlayerDirection direction = CardinalPlayerDirection(game.player.direction);
    if (!GetPlayerAnimations()[PlayerKneelClip + static_cast<std::size_t>(direction)]) return false;
    game.player.direction = direction;
    game.player.moving = false;
    game.player.kneeling = true;
    game.player.kneelElapsed = 0.0f;
    return true;
}

// Interacts with the closest NPC or landed coin drop in the player's view.
inline MapObject* InteractWithWorld(GameState& game, bool& collectedCoins, std::string& error)
{
    collectedCoins = false;
    error.clear();
    if (IsMapTransitionActive(game) || game.player.hitRemaining > 0.0f || game.player.kneeling ||
        !game.pendingMonologue.empty() || game.monologueOriginalDirection) return nullptr;

    float facingX = 0.0f, facingY = 0.0f;
    switch (game.player.direction)
    {
    case PlayerDirection::Down: facingY = 1.0f; break;
    case PlayerDirection::Up: facingY = -1.0f; break;
    case PlayerDirection::Left: facingX = -1.0f; break;
    case PlayerDirection::Right: facingX = 1.0f; break;
    case PlayerDirection::Northwest: facingX = -0.70710678f; facingY = -0.70710678f; break;
    case PlayerDirection::Northeast: facingX = 0.70710678f; facingY = -0.70710678f; break;
    case PlayerDirection::Southwest: facingX = -0.70710678f; facingY = 0.70710678f; break;
    case PlayerDirection::Southeast: facingX = 0.70710678f; facingY = 0.70710678f; break;
    }

    constexpr float maxDistance = 100.0f;
    constexpr float maxSideDistance = 48.0f;
    float closestDistanceSquared = maxDistance * maxDistance;
    MapObject* closest = nullptr;
    for (MapObject& object : game.activeMap.objects)
    {
        if (object.type != MapObjectType::Npc || !IsNpcAlive(object) || IsStationaryNpc(object) ||
            (object.enemy && !object.passive)) continue;
        const float dx = object.x - game.player.x, dy = object.y - game.player.y;
        const float distanceSquared = dx * dx + dy * dy;
        if (dx * facingX + dy * facingY <= 0.0f ||
            std::abs(dx * facingY - dy * facingX) > maxSideDistance || distanceSquared > closestDistanceSquared) continue;
        closest = &object;
        closestDistanceSquared = distanceSquared;
    }
    std::optional<std::size_t> closestLoot;
    for (std::size_t i = 0; i < game.lootDrops.size(); ++i)
    {
        const LootDrop& drop = game.lootDrops[i];
        if (drop.elapsed < LootDrop::landingDuration) continue;
        const float dx = drop.x - game.player.x;
        const float dy = drop.y - Player::HitboxCenterY(game.player.y);
        const float distanceSquared = dx * dx + dy * dy;
        if (dx * facingX + dy * facingY <= 0.0f ||
            std::abs(dx * facingY - dy * facingX) > maxSideDistance ||
            distanceSquared > maxDistance * maxDistance ||
            (closest || closestLoot ? distanceSquared >= closestDistanceSquared : false)) continue;
        closestLoot = i;
        closestDistanceSquared = distanceSquared;
    }
    if (closestLoot)
    {
        const bool isCoinDrop = game.lootDrops[*closestLoot].type == LootType::Coins;
        const auto amount = isCoinDrop ? static_cast<std::uint64_t>(game.lootDrops[*closestLoot].amount) : 0;
        ItemDefinition item;
        if (!isCoinDrop && !LoadItemDefinition("test_potion", item, error)) return nullptr;
        if (CollectLootDrop(game.lootDrops, *closestLoot, game.player.coins))
        {
            if (isCoinDrop)
            {
                game.coinPickupNotices.push_back({ amount });
                collectedCoins = true;
            }
            else
            {
                game.inventory.push_back(item.id);
                game.itemPickupNotices.push_back({ item.name, item.icon });
            }
            StartPlayerKneel(game);
        }
        return nullptr;
    }
    if (!closest) return nullptr;

    closest->npcMoving = false;
    closest->npcWalkWait = 2.0f;
    const float dx = game.player.x - closest->x, dy = game.player.y - closest->y;
    const PlayerDirection direction = std::abs(dx) > std::abs(dy)
        ? (dx < 0.0f ? PlayerDirection::Left : PlayerDirection::Right)
        : (dy < 0.0f ? PlayerDirection::Up : PlayerDirection::Down);
    if (closest->npcDirection != direction)
    {
        closest->npcDirection = direction;
        closest->npcAnimationTime = 0.0;
    }
    return closest;
}

inline bool IsNpcPositionBlocked(const GameState& game, const MapObject& npc, float x, float y)
{
    if (IsWallBlockingPosition(game.activeMap, x, y) ||
        IsLootDropBlockingMovement(game, npc.x, npc.y, x, y)) return true;
    for (const MapObject& other : game.activeMap.objects)
    {
        if (&other != &npc && other.solid && (other.type != MapObjectType::Npc || IsNpcAlive(other)) &&
            IsCharacterOverlappingObject(x, y, other))
            return true;
    }
    return std::abs(x - game.player.x) < Player::hitboxSize &&
        std::abs(Player::HitboxCenterY(y) - Player::HitboxCenterY(game.player.y)) < Player::hitboxSize;
}

// Advances an eligible NPC along its walking area, choosing a reachable cell when idle.
inline void UpdateNpcWalking(GameState& game, MapObject& npc, float deltaTime)
{
    if (!IsNpcAlive(npc) || IsStationaryNpc(npc) || !npc.walkingAreaEnabled || npc.walkingCells.empty())
    {
        if (npc.npcMoving) npc.npcAnimationTime = 0.0;
        npc.npcMoving = false;
        return;
    }
    if (deltaTime <= 0.0f) return;
    static std::mt19937 random(std::random_device{}());
    if (!npc.npcMoving)
    {
        npc.npcWalkWait -= deltaTime;
        if (npc.npcWalkWait > 0.0f) return;
        npc.npcWalkWait = std::uniform_real_distribution<float>(2.0f, 4.0f)(random);
        if (!std::isfinite(npc.x) || !std::isfinite(npc.y) || std::abs(npc.x) > 64000000.0f || std::abs(npc.y) > 64000000.0f) return;
        const WalkingCell current{ static_cast<int>(std::floor(npc.x / 64.0f)), static_cast<int>(std::floor(npc.y / 64.0f)) };
        const auto contains = [&](WalkingCell cell) { return std::find(npc.walkingCells.begin(), npc.walkingCells.end(), cell) != npc.walkingCells.end(); };
        if (!contains(current)) return;
        const float centerX = current.x * 64.0f + 32.0f, centerY = current.y * 64.0f + 32.0f;
        if (std::abs(npc.x - centerX) > 0.01f || std::abs(npc.y - centerY) > 0.01f)
        {
            npc.npcTargetX = centerX;
            npc.npcTargetY = centerY;
        }
        else
        {
            const WalkingCell neighbors[] = { { current.x - 1, current.y }, { current.x + 1, current.y },
                { current.x, current.y - 1 }, { current.x, current.y + 1 } };
            std::vector<WalkingCell> candidates;
            bool hasAdjacentCell = false;
            for (WalkingCell cell : neighbors)
            {
                if (!contains(cell)) continue;
                hasAdjacentCell = true;
                if (!IsNpcPositionBlocked(game, npc, cell.x * 64.0f + 32.0f, cell.y * 64.0f + 32.0f))
                    candidates.push_back(cell);
            }
            if (candidates.empty())
            {
#ifdef _DEBUG
                if (hasAdjacentCell)
                    std::cout << "[NPC] Movement blocked: no free adjacent Walking-Area cell for NPC '" << npc.id
                        << "' on map '" << game.activeMap.id << "'.\n";
#endif
                return;
            }
            const WalkingCell target = candidates[std::uniform_int_distribution<std::size_t>(0, candidates.size() - 1)(random)];
            npc.npcTargetX = target.x * 64.0f + 32.0f;
            npc.npcTargetY = target.y * 64.0f + 32.0f;
        }
        npc.npcMoving = true;
        npc.npcAnimationTime = 0.0;
    }

    const float dx = npc.npcTargetX - npc.x, dy = npc.npcTargetY - npc.y;
    const float distance = std::sqrt(dx * dx + dy * dy);
    if (distance <= 0.001f) { npc.npcMoving = false; npc.npcAnimationTime = 0.0; return; }
    const PlayerDirection direction = std::abs(dx) > std::abs(dy)
        ? (dx < 0.0f ? PlayerDirection::Left : PlayerDirection::Right)
        : (dy < 0.0f ? PlayerDirection::Up : PlayerDirection::Down);
    if (npc.npcDirection != direction) { npc.npcDirection = direction; npc.npcAnimationTime = 0.0; }
    const float travel = (std::min)(distance, 90.0f * deltaTime);
    const int steps = (std::max)(1, static_cast<int>(std::ceil(travel / 8.0f)));
    const float stepX = dx / distance * travel / steps, stepY = dy / distance * travel / steps;
    for (int i = 0; i < steps; ++i)
    {
        if (IsNpcPositionBlocked(game, npc, npc.x + stepX, npc.y + stepY))
        {
#ifdef _DEBUG
            std::cout << "[NPC] Movement blocked for NPC '" << npc.id << "' on map '" << game.activeMap.id
                << "' at (" << npc.x + stepX << ", " << npc.y + stepY << ").\n";
#endif
            npc.npcMoving = false;
            npc.npcAnimationTime = 0.0;
            return;
        }
        npc.x += stepX;
        npc.y += stepY;
    }
    if (travel >= distance)
    {
        npc.x = npc.npcTargetX; npc.y = npc.npcTargetY;
        npc.npcMoving = false;
        npc.npcAnimationTime = 0.0;
    }
}

// Moves a hit NPC without crossing collision boundaries and preserves its return route.
inline float UpdateNpcKnockback(GameState& game, MapObject& npc, float deltaTime)
{
    const float elapsed = (std::min)(npc.knockbackRemaining, (std::max)(0.0f, deltaTime));
    if (elapsed <= 0.0f) return 0.0f;
    const float distance = MapObject::knockbackDistance * elapsed / MapObject::knockbackDuration;
    const int steps = (std::max)(1, static_cast<int>(std::ceil(distance)));
    const float stepX = npc.knockbackX * distance / steps, stepY = npc.knockbackY * distance / steps;
    for (int i = 0; i < steps; ++i)
    {
        if (IsNpcPositionBlocked(game, npc, npc.x + stepX, npc.y + stepY))
        {
            npc.knockbackRemaining = 0.0f;
            return npc.vortexRecoveryRemaining > 0.0f ? elapsed * static_cast<float>(i) / steps : elapsed;
        }
        if (npc.npcAggro || npc.npcReturning) npc.npcReturnPath.emplace_back(npc.x, npc.y);
        npc.x += stepX;
        npc.y += stepY;
    }
    npc.knockbackRemaining = (std::max)(0.0f, npc.knockbackRemaining - elapsed);
    return elapsed;
}

// Starts an attack only when gameplay is active and a directional attack clip is available.
inline void StartPlayerAttack(GameState& game)
{
    if (IsMapTransitionActive(game) || game.player.attacking || game.player.kneeling ||
        !game.pendingMonologue.empty() || game.monologueOriginalDirection) return;
    const PlayerDirection direction = CardinalPlayerDirection(game.player.direction);
    const auto& animation = GetPlayerAnimations()[12 + static_cast<std::size_t>(direction)];
    if (!animation) return;
    game.player.direction = direction;
    game.player.moving = false;
    game.player.currentAttackDamage = CalculatePlayerAttackDamage(game.player);
    game.player.currentAttackFullPower = game.player.stamina >= Player::maxStamina && game.player.attackDamage > 0;
    game.player.stamina = 0.0f;
    game.player.sprintExhausted = true;
    game.player.attacking = true;
    game.player.attackElapsed = 0.0f;
    game.player.attackDamageApplied = false;
}

// Drains stamina while sprinting and applies recovery subject to exhaustion stop requirements.
inline void UpdatePlayerStamina(Player& player, float deltaTime, bool sprinting)
{
    if (sprinting)
    {
        player.stamina = (std::max)(0.0f, player.stamina - Player::staminaDrainPerSecond * deltaTime);
        if (player.stamina == 0.0f)
        {
            player.sprintExhausted = true;
            player.staminaRecoveryRequiresStop = true;
        }
    }
    else if (!player.staminaRecoveryRequiresStop || (!player.moving && deltaTime > 0.0f))
    {
        player.staminaRecoveryRequiresStop = false;
        player.stamina = (std::min)(Player::maxStamina, player.stamina + Player::staminaRecoveryPerSecond * deltaTime);
    }
}

// Effects continue during map transitions; movement and trigger checks are paused.
inline void UpdateGame(GameState& game, float deltaTime)
{
    game.enemyHits = 0;
    if (!game.pendingMonologue.empty() || game.monologueOriginalDirection) return;
    if (!game.input.sprint) game.player.sprintExhausted = false;
    UpdateMagicEffects(game.magicEffects, deltaTime);
    UpdateDamageNumbers(game.damageNumbers, deltaTime);
    game.player.blockNoticeRemaining = (std::max)(0.0f, game.player.blockNoticeRemaining - deltaTime);
    game.healthWarningTime = game.player.health < Player::maxHealth * 0.2f
        ? std::fmod(game.healthWarningTime + (std::max)(0.0f, deltaTime), 2.0f) : 0.0f;
    UpdateCameraShake(game.cameraShake, deltaTime);
    UpdateWeather(game.weather, deltaTime);
    for (MapObject& object : game.activeMap.objects)
    {
        if (object.type == MapObjectType::Npc)
        {
            const float frozenTime = IsMapTransitionActive(game) && object.frostRemaining > 0.0f
                ? deltaTime : (std::min)(deltaTime, object.frostRemaining);
            object.npcAnimationTime += deltaTime - frozenTime;
            object.hitRemaining = (std::max)(0.0f, object.hitRemaining - deltaTime);
        }
    }

    if (IsMapTransitionActive(game))
    {
        game.player.moving = false;
        UpdatePlayerStamina(game.player, deltaTime, false);
        for (MapObject& object : game.activeMap.objects)
            if (object.type == MapObjectType::Npc && object.npcMoving)
            {
                object.npcMoving = false;
                object.npcWalkWait = 2.0f;
                object.npcAnimationTime = 0.0;
            }
        UpdateMapTransition(game, deltaTime);
        return;
    }

    UpdateCoinPickupNotices(game.coinPickupNotices, deltaTime);
    UpdateItemPickupNotices(game.itemPickupNotices, deltaTime);
    UpdateLootDrops(game.lootDrops, deltaTime);
    game.player.hitRemaining = (std::max)(0.0f, game.player.hitRemaining - deltaTime);
    game.player.hitFlashRemaining = (std::max)(0.0f, game.player.hitFlashRemaining - deltaTime);
    for (MapObject& object : game.activeMap.objects)
    {
        if (object.type != MapObjectType::Npc || !IsNpcAlive(object)) continue;
        object.attackStunRemaining = (std::max)(0.0f, object.attackStunRemaining - deltaTime);
        object.hitFlashRemaining = (std::max)(0.0f, object.hitFlashRemaining - deltaTime);
        object.npcDetectionMarkerRemaining = (std::max)(0.0f, object.npcDetectionMarkerRemaining - deltaTime);
        UpdateNpcFire(game, object, deltaTime);
        if (!IsNpcAlive(object)) continue;
        const float frozenTime = (std::min)(deltaTime, object.frostRemaining);
        object.frostRemaining -= frozenTime;
        const float activeTime = deltaTime - frozenTime;
        if (frozenTime > 0.0f && activeTime <= 0.0f) continue;
        const float knockbackTime = object.knockbackRemaining > 0.0f ? UpdateNpcKnockback(game, object, activeTime) : 0.0f;
        float aiTime = (std::max)(0.0f, activeTime - knockbackTime);
        if (object.vortexRecoveryRemaining > 0.0f)
        {
            const float recoveryTime = (std::min)(aiTime, object.vortexRecoveryRemaining);
            object.vortexRecoveryRemaining -= recoveryTime;
            aiTime -= recoveryTime;
            if (aiTime <= 0.0f) continue;
        }
        if (!UpdateEnemyAI(game, object, aiTime, deltaTime - aiTime)) UpdateNpcWalking(game, object, aiTime);
    }
    game.player.sparkleRemaining = (std::max)(0.0f, game.player.sparkleRemaining - (std::max)(0.0f, deltaTime));

    if (game.player.kneeling)
    {
        const auto& animation = GetPlayerAnimations()[PlayerKneelClip +
            static_cast<std::size_t>(CardinalPlayerDirection(game.player.direction))];
        if (animation)
        {
            game.player.kneelElapsed += (std::max)(0.0f, deltaTime);
            if (game.player.kneelElapsed >= animation->frameDuration * static_cast<float>(animation->frames.size()))
            {
                game.player.kneeling = false;
                game.player.kneelElapsed = 0.0f;
            }
        }
        return;
    }

    if (game.player.attacking)
    {
        if (deltaTime > 0.0f) game.player.staminaRecoveryRequiresStop = false;
        const auto& animation = GetPlayerAnimations()[12 + static_cast<std::size_t>(game.player.direction)];
        game.player.attackElapsed += deltaTime * Player::attackAnimationSpeedMultiplier;
        const float duration = animation->frameDuration * static_cast<float>(animation->frames.size());
        if (game.player.attackElapsed >= duration * 0.5f) ApplyPlayerAttackDamage(game);
        if (game.player.attackElapsed >= duration)
            game.player.attacking = false;
        return;
    }

    const float movementDelta = (std::max)(0.0f, deltaTime);
    float moveX = 0.0f;
    float moveY = 0.0f;

    if (game.input.left) moveX -= 1.0f;
    if (game.input.right) moveX += 1.0f;
    if (game.input.up) moveY -= 1.0f;
    if (game.input.down) moveY += 1.0f;

    const float length = std::sqrt((moveX * moveX) + (moveY * moveY));
    const bool wantsToSprint = game.input.sprint && !game.player.sprintExhausted &&
        game.player.stamina > 0.0f && length > 0.0f;
    const float movementSpeed = game.player.speed * (wantsToSprint ? Player::sprintSpeedMultiplier : 1.0f);
    if (length > 0.0f)
    {
        moveX /= length;
        moveY /= length;
    }

    // Check axes separately so diagonal movement can slide along obstacles.
    const float previousX = game.player.x;
    const float previousY = game.player.y;
    const float nextX = game.player.x + (moveX * movementSpeed * movementDelta);
    if (!IsSolidObjectBlockingPosition(game, nextX, game.player.y) &&
        !IsLootDropBlockingMovement(game, game.player.x, game.player.y, nextX, game.player.y) &&
        !IsWallBlockingMovement(game.activeMap, game.player.x, game.player.y, nextX, game.player.y))
    {
        game.player.x = nextX;
    }

    const float nextY = game.player.y + (moveY * movementSpeed * movementDelta);
    if (!IsSolidObjectBlockingPosition(game, game.player.x, nextY) &&
        !IsLootDropBlockingMovement(game, game.player.x, game.player.y, game.player.x, nextY) &&
        !IsWallBlockingMovement(game.activeMap, game.player.x, game.player.y, game.player.x, nextY))
    {
        game.player.y = nextY;
    }

    const float actualX = game.player.x - previousX;
    const float actualY = game.player.y - previousY;
    game.player.moving = actualX != 0.0f || actualY != 0.0f;
    UpdatePlayerStamina(game.player, movementDelta, wantsToSprint && game.player.moving);
    const float facingX = game.player.moving ? actualX : moveX;
    const float facingY = game.player.moving ? actualY : moveY;
    if (facingY < 0.0f)
    {
        game.player.direction = facingX < 0.0f ? PlayerDirection::Northwest :
            facingX > 0.0f ? PlayerDirection::Northeast : PlayerDirection::Up;
    }
    else if (facingY > 0.0f)
    {
        game.player.direction = facingX < 0.0f ? PlayerDirection::Southwest :
            facingX > 0.0f ? PlayerDirection::Southeast : PlayerDirection::Down;
    }
    else if (facingX < 0.0f)
    {
        game.player.direction = PlayerDirection::Left;
    }
    else if (facingX > 0.0f)
    {
        game.player.direction = PlayerDirection::Right;
    }

    UpdateTriggers(game);
}
