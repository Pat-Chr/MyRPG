#pragma once

#include <Windows.h>
#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "AnimationLoader.h"
#include "LootDropRenderer.h"
#include "Combat.h"
#include "DamageNumberRenderer.h"
#include "EnemyAI.h"
#include "GameTypes.h"
#include "MagicRenderer.h"
#include "WeatherRenderer.h"

inline constexpr float GameCameraZoom = 4.0f / 3.0f;

inline bool IsMapObjectVisible(const sf::View& view, const Viewport& viewport, const GameState& game, const MapObject& object)
{
    constexpr float objectHalfSize = 32.0f;
    const sf::Vector2f center = view.getCenter();
    const sf::Vector2f halfSize = view.getSize() * 0.5f;
    const float relativeX = object.x - game.player.x + game.cameraShake.offsetX + viewport.width * 0.5f - center.x;
    const float relativeY = object.y - game.player.y + game.cameraShake.offsetY + viewport.height * 0.5f - center.y;

    return relativeX + objectHalfSize >= -halfSize.x && relativeX - objectHalfSize <= halfSize.x &&
        relativeY + objectHalfSize >= -halfSize.y && relativeY - objectHalfSize <= halfSize.y;
}

/**
 * @brief Converts world coordinates to screen coordinates.
 * 
 * Since SFML does not provide a native camera, the player acts as a virtual
 * camera center. World coordinates are shifted relative to the player and
 * centered on the screen (half of the viewport).
 * 
 * @param worldX X-coordinate in the game world.
 * @param worldY Y-coordinate in the game world.
 * @param game Current game state containing the player position.
 * @param viewport Current viewport dimensions.
 * @return sf::Vector2f Screen position for the given world coordinates.
 */
inline sf::Vector2f WorldToScreen(float worldX, float worldY, const GameState& game, const Viewport& viewport)
{
    const float halfWidth = static_cast<float>(viewport.width) * 0.5f;
    const float halfHeight = static_cast<float>(viewport.height) * 0.5f;

    return sf::Vector2f((worldX - game.player.x) + halfWidth + game.cameraShake.offsetX,
                        (worldY - game.player.y) + halfHeight + game.cameraShake.offsetY);
}

inline sf::Color HealthBarColor(float ratio, float warningTime)
{
    if (ratio >= 0.5f) return sf::Color(55, 190, 80);
    if (ratio >= 0.2f) return sf::Color(230, 190, 45);
    const float brightness = 0.725f + 0.275f * std::cos(warningTime * std::numbers::pi_v<float>);
    return sf::Color(static_cast<std::uint8_t>(std::lround(220.0f * brightness)),
                     static_cast<std::uint8_t>(std::lround(50.0f * brightness)),
                     static_cast<std::uint8_t>(std::lround(50.0f * brightness)));
}

enum class TextureFiltering { Nearest, Linear };

/**
 * @brief Loads and caches a texture by path and filtering mode for reuse during rendering.
 *
 * Returns nullptr when loading fails.
 */
inline sf::Texture* GetCachedTexture(const std::string& path, TextureFiltering filtering = TextureFiltering::Nearest)
{
    static std::unordered_map<std::string, sf::Texture> nearestTextures;
    static std::unordered_map<std::string, sf::Texture> linearTextures;
    auto& textureCache = filtering == TextureFiltering::Linear ? linearTextures : nearestTextures;

    auto existing = textureCache.find(path);
    if (existing != textureCache.end())
    {
        return &existing->second;
    }

    sf::Texture texture;
    if (!texture.loadFromFile(path))
    {
        return nullptr;
    }

    texture.setSmooth(filtering == TextureFiltering::Linear);

    auto [created, inserted] = textureCache.emplace(path, std::move(texture));
    if (!inserted)
    {
        return nullptr;
    }

    return &created->second;
}

inline sf::Texture* GetLootBagTexture()
{
    static bool loadAttempted = false;
    static sf::Texture* texture = nullptr;
    if (!loadAttempted)
    {
        loadAttempted = true;
        texture = GetCachedTexture("Assets/Items/loot_bag.png");
        if (!texture) std::cerr << "Failed to load loot bag sprite sheet: Assets/Items/loot_bag.png\n";
    }
    return texture;
}

// Keeps bilinear filtering within a tile instead of sampling neighboring atlas regions.
inline sf::Texture* GetCachedFilteredTile(const std::string& path, const sf::IntRect& rect)
{
    using TileKey = std::tuple<std::string, int, int, int, int>;
    static std::map<TileKey, std::optional<sf::Texture>> tiles;
    static std::unordered_map<std::string, std::optional<sf::Image>> images;
    const TileKey key{ path, rect.position.x, rect.position.y, rect.size.x, rect.size.y };
    const auto [tile, inserted] = tiles.try_emplace(key);
    if (!inserted) return tile->second ? &*tile->second : nullptr;

    auto [image, imageInserted] = images.try_emplace(path);
    if (imageInserted)
    {
        image->second.emplace();
        if (!image->second->loadFromFile(path))
        {
            std::cerr << "Failed to load tile image: " << path << '\n';
            image->second.reset();
        }
    }
    if (!image->second) return nullptr;

    const sf::Vector2u size = image->second->getSize();
    if (rect.position.x < 0 || rect.position.y < 0 || rect.size.x <= 0 || rect.size.y <= 0 ||
        static_cast<std::uint64_t>(rect.position.x) + rect.size.x > size.x ||
        static_cast<std::uint64_t>(rect.position.y) + rect.size.y > size.y)
    {
        std::cerr << "Tile outside texture: " << path << ':' << rect.position.x << ',' << rect.position.y << ','
                  << rect.size.x << ',' << rect.size.y << '\n';
        return nullptr;
    }

    tile->second.emplace();
    if (!tile->second->loadFromImage(*image->second, false, rect))
    {
        std::cerr << "Failed to create tile texture: " << path << ':' << rect.position.x << ',' << rect.position.y << ','
                  << rect.size.x << ',' << rect.size.y << '\n';
        tile->second.reset();
        return nullptr;
    }
    tile->second->setSmooth(true);
    return &*tile->second;
}

// Validates and caches NPC animation clips, then selects the clip matching its current state.
inline const SpriteAnimation* GetNpcAnimation(const MapObject& object, const sf::Texture& texture)
{
    if (object.type != MapObjectType::Npc || object.hasTile) return nullptr;
    static std::unordered_map<std::string, std::optional<NpcAnimations>> cache;
    auto found = cache.find(object.spritePath);
    if (found == cache.end())
    {
        const std::string path = "Assets/Animations/Characters/" + std::filesystem::path(object.spritePath).stem().string() + ".anim";
        std::error_code ec;
        const bool exists = std::filesystem::exists(path, ec);
        std::optional<NpcAnimations> loaded;
        if (ec)
            std::fprintf(stderr, "Failed to inspect NPC animation: %s (%s)\n", path.c_str(), ec.message().c_str());
        else if (exists)
        {
            const NpcAnimations* definition = GetNpcAnimations(object.spritePath);
            NpcAnimations animations = definition ? *definition : NpcAnimations{};
            bool valid = definition != nullptr;
            for (std::size_t i = 0; valid && i < animations.size(); ++i)
            {
                if (!animations[i]) continue;
                const SpriteAnimation& animation = *animations[i];
                if ((i < 4 || i == NpcStaticClip) && animation.texturePath != object.spritePath)
                {
                    std::fprintf(stderr, "NPC base animation texture does not match object: %s\n", path.c_str());
                    valid = false; break;
                }
                const sf::Texture* clipTexture = animation.texturePath == object.spritePath ? &texture : GetCachedTexture(animation.texturePath);
                if (!clipTexture)
                {
                    std::fprintf(stderr, "Failed to load NPC animation texture '%s': %s\n", animation.texturePath.c_str(), path.c_str());
                    valid = false; break;
                }
                const sf::Vector2u size = clipTexture->getSize();
                for (const sf::IntRect& frame : animation.frames)
                {
                    if (static_cast<unsigned>(frame.position.x) > size.x || static_cast<unsigned>(frame.position.y) > size.y ||
                        static_cast<unsigned>(frame.size.x) > size.x - static_cast<unsigned>(frame.position.x) ||
                        static_cast<unsigned>(frame.size.y) > size.y - static_cast<unsigned>(frame.position.y))
                    {
                        std::fprintf(stderr, "NPC animation frame is outside sprite sheet '%s': %s\n", animation.texturePath.c_str(), path.c_str());
                        valid = false; break;
                    }
                }
            }
            if (valid) loaded = std::move(animations);
        }
        found = cache.emplace(object.spritePath, std::move(loaded)).first;
    }
    if (!found->second) return nullptr;
    const std::size_t direction = static_cast<std::size_t>(object.npcDirection);
    const std::size_t idle = direction < 4 ? direction : 0;
    const std::size_t clip = object.hitRemaining > 0.0f && (*found->second)[NpcHitClip] ? NpcHitClip :
        (*found->second)[NpcStaticClip] ? NpcStaticClip :
        object.npcAttacking && (*found->second)[NpcAttackClip + idle] ? NpcAttackClip + idle :
        object.npcMoving && (*found->second)[idle + 4] ? idle + 4 : idle;
    return &*(*found->second)[clip];
}

// Computes the looping frame index from elapsed animation time and frame duration.
inline std::size_t GetAnimationFrameIndex(const SpriteAnimation& animation, double elapsed)
{
    return static_cast<std::size_t>(std::fmod(elapsed / animation.frameDuration, static_cast<double>(animation.frames.size())));
}

// Returns the sprite-sheet rectangle for the animation frame active at the given time.
inline sf::IntRect GetNpcFrame(const SpriteAnimation& animation, double elapsed)
{
    return animation.frames[GetAnimationFrameIndex(animation, elapsed)];
}

struct SpriteShadowData
{
    std::vector<std::optional<sf::Texture>> frames;
    std::vector<float> bottoms;
};

// Builds blurred alpha-mask shadow textures and visible-foot offsets for each animation frame.
inline SpriteShadowData BuildSpriteShadowData(const SpriteAnimation& animation, const sf::Texture& texture, const char* owner)
{
    constexpr int shadowBlurX = 3;
    constexpr int shadowBlurY = 7;
    SpriteShadowData data;
    const sf::Image mask = texture.copyToImage();
    const sf::Vector2u maskSize = mask.getSize();
    if (maskSize.x == 0u || maskSize.y == 0u)
    {
        std::fprintf(stderr, "Failed to create %s shadow mask: %s\n", owner, animation.texturePath.c_str());
        return data;
    }

    for (const sf::IntRect& frame : animation.frames)
    {
        float bottom = static_cast<float>(frame.size.y);
        const unsigned int left = (std::min)(static_cast<unsigned int>(frame.position.x), maskSize.x);
        const unsigned int top = (std::min)(static_cast<unsigned int>(frame.position.y), maskSize.y);
        const unsigned int right = static_cast<unsigned int>((std::min)(
            static_cast<std::uint64_t>(frame.position.x) + frame.size.x, static_cast<std::uint64_t>(maskSize.x)));
        const unsigned int endY = static_cast<unsigned int>((std::min)(
            static_cast<std::uint64_t>(frame.position.y) + frame.size.y, static_cast<std::uint64_t>(maskSize.y)));
        bool found = false;
        for (unsigned int y = endY; y > top && !found; --y)
        {
            for (unsigned int x = left; x < right; ++x)
            {
                if (mask.getPixel({ x, y - 1 }).a != 0)
                {
                    bottom = static_cast<float>(y - static_cast<unsigned int>(frame.position.y));
                    found = true;
                    break;
                }
            }
        }

        data.bottoms.push_back(bottom);
        data.frames.emplace_back();
        if (static_cast<std::uint64_t>(frame.position.x) + frame.size.x > maskSize.x ||
            static_cast<std::uint64_t>(frame.position.y) + frame.size.y > maskSize.y)
        {
            std::fprintf(stderr, "%s shadow frame is outside sprite sheet: %s\n", owner, animation.texturePath.c_str());
            continue;
        }

        const int width = frame.size.x + 2 * shadowBlurX;
        const int height = frame.size.y + 2 * shadowBlurY;
        std::vector<float> horizontal(static_cast<std::size_t>(width) * height, 0.0f);
        for (int y = 0; y < frame.size.y; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                unsigned int sum = 0;
                for (int dx = -shadowBlurX; dx <= shadowBlurX; ++dx)
                {
                    const int sourceX = x - shadowBlurX + dx;
                    if (sourceX >= 0 && sourceX < frame.size.x)
                    {
                        sum += mask.getPixel({ static_cast<unsigned int>(frame.position.x + sourceX),
                                               static_cast<unsigned int>(frame.position.y + y) }).a;
                    }
                }
                horizontal[static_cast<std::size_t>(y + shadowBlurY) * width + x] =
                    static_cast<float>(sum) / (2 * shadowBlurX + 1);
            }
        }

        sf::Image blurred({ static_cast<unsigned int>(width), static_cast<unsigned int>(height) }, sf::Color(64, 64, 64, 0));
        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                float sum = 0.0f;
                for (int dy = -shadowBlurY; dy <= shadowBlurY; ++dy)
                {
                    const int sourceY = y + dy;
                    if (sourceY >= 0 && sourceY < height)
                        sum += horizontal[static_cast<std::size_t>(sourceY) * width + x];
                }
                const auto alpha = static_cast<std::uint8_t>(std::round(sum / (2 * shadowBlurY + 1)));
                blurred.setPixel({ static_cast<unsigned int>(x), static_cast<unsigned int>(y) }, sf::Color(64, 64, 64, alpha));
            }
        }

        auto& shadowFrame = data.frames.back();
        shadowFrame.emplace();
        if (!shadowFrame->loadFromImage(blurred))
        {
            std::fprintf(stderr, "Failed to upload %s shadow mask: %s\n", owner, animation.texturePath.c_str());
            shadowFrame.reset();
        }
        else
        {
            shadowFrame->setSmooth(true);
        }
    }
    return data;
}

// Draws a cached frame shadow aligned to the sprite's visible bottom edge.
inline void DrawSpriteShadow(sf::RenderTarget& target, const SpriteShadowData& data, std::size_t frameIndex,
                             const sf::IntRect& frame, const sf::Vector2f& spritePosition,
                             float scaleX, float scaleY)
{
    constexpr int shadowBlurX = 3;
    constexpr int shadowBlurY = 7;
    constexpr float shadowHeightScale = 0.4f;
    if (frameIndex >= data.frames.size() || frameIndex >= data.bottoms.size() || !data.frames[frameIndex].has_value())
        return;

    const float frameHeight = static_cast<float>(frame.size.y);
    sf::Sprite shadow(*data.frames[frameIndex]);
    shadow.setOrigin({ static_cast<float>(frame.size.x) * 0.5f + shadowBlurX, data.bottoms[frameIndex] + shadowBlurY });
    shadow.setScale({ scaleX, -scaleY * shadowHeightScale });
    shadow.setPosition({ spritePosition.x, spritePosition.y + (data.bottoms[frameIndex] - frameHeight * 0.5f) * scaleY - 5.0f });
    shadow.setColor(sf::Color(255, 255, 255, 100));
    target.draw(shadow);
}

// Returns lazily built shadow data cached for an NPC sprite, direction, and animation state.
inline const SpriteShadowData* GetNpcShadowData(const MapObject& object, const SpriteAnimation& animation, const sf::Texture& texture)
{
    static std::unordered_map<std::string, std::optional<SpriteShadowData>> cache;
    const NpcAnimations* definition = GetNpcAnimations(object.spritePath);
    const bool hit = object.hitRemaining > 0.0f && definition && (*definition)[NpcHitClip];
    const std::string key = object.spritePath + "#" + std::to_string(static_cast<int>(object.npcDirection)) +
        "#" + animation.texturePath + "#" + (hit ? "hit" : object.npcAttacking ? "attack" : object.npcMoving ? "walk" : "idle");
    auto found = cache.find(key);
    if (found == cache.end())
    {
        found = cache.emplace(key, BuildSpriteShadowData(animation, texture, "NPC")).first;
    }
    return &found->second.value();
}

/**
 * @brief Renders the map's default ground over the visible area with a one-tile margin.
 *
 * Uses the configured texture or tile rectangle when available, and falls back to
 * a solid green tile when the texture or configured tile cannot be used.
 */
inline void RenderDefaultGround(sf::RenderTarget& target, const Viewport& viewport, const GameState& game)
{
    if (game.activeMap.defaultGroundPath.empty())
    {
        return;
    }

    constexpr float tileSize = 64.0f;
    const float halfWidth = static_cast<float>(viewport.width) * 0.5f;
    const float halfHeight = static_cast<float>(viewport.height) * 0.5f;
    // Calculates the tile area around the player, expanded by one tile in every direction.
    const int firstTileX = static_cast<int>(std::floor((game.player.x - halfWidth) / tileSize)) - 1;
    const int lastTileX = static_cast<int>(std::ceil((game.player.x + halfWidth) / tileSize)) + 1;
    const int firstTileY = static_cast<int>(std::floor((game.player.y - halfHeight) / tileSize)) - 1;
    const int lastTileY = static_cast<int>(std::ceil((game.player.y + halfHeight) / tileSize)) + 1;

    sf::Texture* texture = nullptr;
    if (game.activeMap.defaultGroundTile)
    {
        const GroundTile& tile = *game.activeMap.defaultGroundTile;
        texture = GetCachedFilteredTile(game.activeMap.defaultGroundPath,
                                       sf::IntRect({ tile.x, tile.y }, { tile.width, tile.height }));
    }
    else
    {
        texture = GetCachedTexture(game.activeMap.defaultGroundPath, TextureFiltering::Linear);
    }

    if (texture != nullptr)
    {
        sf::Sprite ground(*texture);
        const sf::Vector2u textureSize = texture->getSize();
        ground.setOrigin({ textureSize.x * 0.5f, textureSize.y * 0.5f });
        ground.setScale({ tileSize / textureSize.x, tileSize / textureSize.y });

        for (int tileY = firstTileY; tileY <= lastTileY; ++tileY)
            for (int tileX = firstTileX; tileX <= lastTileX; ++tileX)
            {
                ground.setPosition(WorldToScreen(tileX * tileSize, tileY * tileSize, game, viewport));
                target.draw(ground);
            }
        return;
    }

    // Fallback: a simple green rectangle when no texture is available.
    sf::RectangleShape ground({ tileSize, tileSize });
    ground.setOrigin({ tileSize * 0.5f, tileSize * 0.5f });
    ground.setFillColor(sf::Color(72, 152, 76));

    for (int tileY = firstTileY; tileY <= lastTileY; ++tileY)
    {
        for (int tileX = firstTileX; tileX <= lastTileX; ++tileX)
        {
            ground.setPosition(WorldToScreen(tileX * tileSize, tileY * tileSize, game, viewport));
            target.draw(ground);
        }
    }
}

inline sf::Shader* GetNpcHitFlashShader()
{
    static std::optional<sf::Shader> shader = []() -> std::optional<sf::Shader>
    {
        if (!sf::Shader::isAvailable())
        {
            std::fprintf(stderr, "NPC hit flash shaders are not available.\n");
            return std::nullopt;
        }
        std::optional<sf::Shader> loaded(std::in_place);
        if (!loaded->loadFromFile("Assets/Shaders/Combat/npc_hit_flash.frag", sf::Shader::Type::Fragment))
        {
            std::fprintf(stderr, "Failed to load NPC hit flash shader.\n");
            return std::nullopt;
        }
        loaded->setUniform("texture", sf::Shader::CurrentTexture);
        return loaded;
    }();
    return shader ? &*shader : nullptr;
}

inline void DrawSpriteWithHitFlash(sf::RenderTarget& target, const sf::Sprite& sprite, float remaining, float duration)
{
    if (remaining > 0.0f)
    {
        sf::Shader* shader = GetNpcHitFlashShader();
        if (shader)
        {
            shader->setUniform("flash", remaining / duration);
            target.draw(sprite, shader);
            return;
        }
    }
    target.draw(sprite);
}

// Draws one map object with its animation and shadow, or a colored fallback if its texture is unavailable.
inline void RenderMapObject(sf::RenderTarget& target, const Viewport& viewport, const GameState& game,
                            const MapObject& object)
{
    if (object.type == MapObjectType::Npc && !IsNpcAlive(object)) return;
    if (object.type != MapObjectType::Npc && !IsMapObjectVisible(target.getView(), viewport, game, object)) return;
    constexpr float objectSize = 64.0f;
    {
        const sf::Vector2f screenPos = WorldToScreen(object.x, object.y, game, viewport);
        const bool npc = object.type == MapObjectType::Npc;
        const TextureFiltering filtering = npc ? TextureFiltering::Nearest : TextureFiltering::Linear;
        sf::Texture* texture = object.hasTile && !npc
            ? GetCachedFilteredTile(object.spritePath, sf::IntRect({ object.tileX, object.tileY }, { object.tileWidth, object.tileHeight }))
            : GetCachedTexture(object.spritePath, filtering);

        if (texture)
        {
            sf::Sprite sprite(*texture);
            sf::Vector2u textureSize = texture->getSize();
            const SpriteAnimation* animation = nullptr;
            std::size_t frameIndex = 0;
            sf::IntRect frame;
            float animationScale = 1.0f;
            if (object.hasTile && npc)
            {
                sprite.setTextureRect(sf::IntRect({ object.tileX, object.tileY }, { object.tileWidth, object.tileHeight }));
                textureSize = { static_cast<unsigned>(object.tileWidth), static_cast<unsigned>(object.tileHeight) };
            }
            else if (!object.hasTile && (animation = GetNpcAnimation(object, *texture)) != nullptr)
            {
                const NpcAnimations* definition = GetNpcAnimations(object.spritePath);
                const bool hit = object.hitRemaining > 0.0f && definition && (*definition)[NpcHitClip];
                const double elapsed = hit ? (std::max)(0.0,
                    animation->frameDuration * static_cast<double>(animation->frames.size()) - object.hitRemaining) :
                    object.npcAttacking ? object.npcAttackElapsed : object.npcAnimationTime;
                frameIndex = hit || object.npcAttacking
                    ? (std::min)(static_cast<std::size_t>(elapsed / animation->frameDuration), animation->frames.size() - 1)
                    : GetAnimationFrameIndex(*animation, elapsed);
                frame = animation->frames[frameIndex];
                if (animation->texturePath != object.spritePath)
                {
                    texture = GetCachedTexture(animation->texturePath);
                    sprite.setTexture(*texture);
                }
                sprite.setTextureRect(frame);
                textureSize = { static_cast<unsigned>(frame.size.x), static_cast<unsigned>(frame.size.y) };
                animationScale = animation->scale;
            }

            // Centers and scales the sprite to the standard object size (64x64).
            if (textureSize.x > 0u && textureSize.y > 0u)
            {
                sprite.setOrigin({ textureSize.x * 0.5f, textureSize.y * 0.5f });
                sprite.setScale({ animationScale * objectSize / textureSize.x, animationScale * objectSize / textureSize.y });
            }

            sprite.setPosition(screenPos);
            if (animation != nullptr)
            {
                const SpriteShadowData* shadowData = GetNpcShadowData(object, *animation, *texture);
                DrawSpriteShadow(target, *shadowData, frameIndex, frame, screenPos, sprite.getScale().x, sprite.getScale().y);
            }
            DrawSpriteWithHitFlash(target, sprite, object.type == MapObjectType::Npc ? object.hitFlashRemaining : 0.0f,
                                   MapObject::hitFlashDuration);
            return;
        }

        // Fallback rectangle when no texture is available.
        sf::RectangleShape fallback({ objectSize, objectSize });
        fallback.setOrigin({ objectSize * 0.5f, objectSize * 0.5f });
        fallback.setPosition(screenPos);

        if (object.type == MapObjectType::Wall)
        {
            fallback.setFillColor(sf::Color(140, 140, 140));
        }
        else if (object.type == MapObjectType::Npc)
        {
            fallback.setFillColor(object.hitFlashRemaining > 0.0f ? sf::Color::White : sf::Color(225, 180, 130));
        }
        else if (object.type == MapObjectType::Ground)
        {
            fallback.setFillColor(sf::Color(72, 152, 76));
        }
        else
        {
            fallback.setFillColor(sf::Color(110, 138, 110));
        }

        target.draw(fallback);
    }
}

inline void RenderEnemyDetectionMarker(sf::RenderTarget& target, const Viewport& viewport,
                                       const GameState& game, const MapObject& npc)
{
    if ((npc.npcDetectionRemaining <= 0.0f && npc.npcDetectionMarkerRemaining <= 0.0f) || !IsActiveEnemy(npc)) return;
    float halfHeight = 32.0f;
    if (sf::Texture* texture = GetCachedTexture(npc.spritePath))
        if (const SpriteAnimation* animation = GetNpcAnimation(npc, *texture)) halfHeight *= animation->scale;
    const sf::Vector2f position = WorldToScreen(npc.x, npc.y - halfHeight - 22.0f, game, viewport);
    sf::RectangleShape mark({ 5.0f, 13.0f });
    mark.setOrigin({ 2.5f, 0.0f });
    mark.setPosition(position);
    mark.setFillColor(sf::Color(255, 220, 48));
    mark.setOutlineColor(sf::Color(35, 25, 10));
    mark.setOutlineThickness(1.5f);
    target.draw(mark);
    mark.setSize({ 5.0f, 5.0f });
    mark.setPosition({ position.x, position.y + 17.0f });
    target.draw(mark);
}

// Draws non-NPC objects first, then NPCs sorted by world Y for depth ordering.
inline void RenderMapObjects(sf::RenderTarget& target, const Viewport& viewport, const GameState& game)
{
    std::vector<const MapObject*> npcs;
    for (const MapObject& object : game.activeMap.objects)
        if (object.type == MapObjectType::Npc) npcs.push_back(&object);
        else RenderMapObject(target, viewport, game, object);
    std::stable_sort(npcs.begin(), npcs.end(), [](const MapObject* a, const MapObject* b) { return a->y < b->y; });
    for (const MapObject* npc : npcs) RenderMapObject(target, viewport, game, *npc);
}

// Returns NPCs and a null player marker sorted together by world Y for depth rendering.
inline std::vector<const MapObject*> CharacterRenderOrder(const GameState& game)
{
    std::vector<const MapObject*> characters;
    for (const MapObject& object : game.activeMap.objects)
        if (object.type == MapObjectType::Npc) characters.push_back(&object);
    characters.push_back(nullptr);
    std::stable_sort(characters.begin(), characters.end(), [&](const MapObject* left, const MapObject* right)
    {
        const float leftY = left ? left->y : game.player.y;
        const float rightY = right ? right->y : game.player.y;
        return leftY < rightY;
    });
    return characters;
}

/**
 * @brief Renders glowing trigger zones with a pulsing fragment shader.
 *
 * This visual effect is available in Release builds. If shaders are unavailable,
 * an additive translucent rectangle is drawn instead.
 */
inline void RenderTriggerGlow(sf::RenderTarget& target, const Viewport& viewport, const GameState& game)
{
    static const char* fragmentSource = R"(
        uniform vec2 size;
        uniform float time;
        uniform vec3 glowColor;
        void main()
        {
            vec2 p = gl_TexCoord[0].xy;
            vec2 d = abs(p - size * 0.5) - size * 0.5;
            float sdf = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
            float pulse = 0.75 + 0.25 * sin(time * 3.0);
            float a = sdf < 0.0
                ? 0.18 + 0.45 * exp(sdf / 10.0)
                : 0.7 * exp(-sdf / 9.0);
            a *= pulse;
            gl_FragColor = vec4(glowColor * a, a);
        }
    )";

    static sf::Shader shader;
    static const bool shaderReady = sf::Shader::isAvailable()
        && shader.loadFromMemory(std::string_view(fragmentSource), sf::Shader::Type::Fragment);
    static sf::Clock clock;
    if (game.healingPauseRemaining > 0.0f) clock.stop();
    else clock.start();

    constexpr float pad = 28.0f;
    sf::RenderStates states;
    states.blendMode = sf::BlendAdd;
    if (shaderReady)
    {
        shader.setUniform("time", clock.getElapsedTime().asSeconds());
        shader.setUniform("glowColor", sf::Glsl::Vec3(1.0f, 0.82f, 0.35f));
        states.shader = &shader;
    }

    for (const TriggerZone& trigger : game.activeMap.triggers)
    {
        if (!trigger.glow)
        {
            continue;
        }

        const sf::Vector2f origin = WorldToScreen(trigger.x, trigger.y, game, viewport);
        if (!shaderReady)
        {
            sf::RectangleShape area({ trigger.width, trigger.height });
            area.setPosition(origin);
            area.setFillColor(sf::Color(255, 210, 90, 70));
            target.draw(area, states);
            continue;
        }

        const float w = trigger.width;
        const float h = trigger.height;
        const sf::Color white = sf::Color::White;
        const sf::Vector2f tl{ origin.x - pad, origin.y - pad };
        const sf::Vector2f tr{ origin.x + w + pad, origin.y - pad };
        const sf::Vector2f bl{ origin.x - pad, origin.y + h + pad };
        const sf::Vector2f br{ origin.x + w + pad, origin.y + h + pad };
        const sf::Vector2f ttl{ -pad, -pad };
        const sf::Vector2f ttr{ w + pad, -pad };
        const sf::Vector2f tbl{ -pad, h + pad };
        const sf::Vector2f tbr{ w + pad, h + pad };

        const sf::Vertex quad[6] = {
            { tl, white, ttl }, { tr, white, ttr }, { bl, white, tbl },
            { tr, white, ttr }, { br, white, tbr }, { bl, white, tbl }
        };

        shader.setUniform("size", sf::Glsl::Vec2(w, h));
        target.draw(quad, 6, sf::PrimitiveType::Triangles, states);
    }
}

#if defined(_DEBUG) || defined(MYRPG_MAP_EDITOR)
/**
 * @brief Renders debug overlays for trigger zones.
 * 
 * Displays translucent rectangles representing trigger areas. The outline changes
 * color based on whether the player is inside the trigger:
 * - Player inside: light yellow (255, 220, 120)
 * - Player outside: dark yellow (180, 180, 90)
 * 
 * The fill is dark yellow with 35 alpha (120, 120, 0, 35).
 * 
 * @param target SFML target used for rendering.
 * @param viewport Current viewport dimensions.
 * @param game Current game state containing the trigger list and player position.
 */
inline void RenderTriggerDebug(sf::RenderTarget& target, const Viewport& viewport, const GameState& game)
{
    for (const TriggerZone& trigger : game.activeMap.triggers)
    {
        sf::RectangleShape area({ trigger.width, trigger.height });
        area.setPosition(WorldToScreen(trigger.x, trigger.y, game, viewport));
        area.setFillColor(sf::Color(120, 120, 0, 35)); // Dark yellow with 35% opacity.
        area.setOutlineThickness(1.0f);
        // Outline color changes according to the player's position in the trigger.
        area.setOutlineColor(trigger.isPlayerInside ? sf::Color(255, 220, 120) : sf::Color(180, 180, 90));

        target.draw(area);
    }
}
#endif

#ifdef _DEBUG
// Sample wall corners on both sides so the visible polygon follows occlusion boundaries.
inline void RenderEnemyVisionArea(sf::RenderTarget& target, const sf::Vector2f& origin,
                                  const MapObject& enemy, const std::vector<WalkingCell>& walls,
                                  float radius, double centerAngle, double halfAngle,
                                  const sf::Color& fillColor, const sf::Color& outlineColor)
{
    constexpr int arcSegments = 64;
    constexpr double cornerOffset = 0.00001;
    constexpr double pi = std::numbers::pi_v<double>;
    std::vector<double> angles;
    for (int i = 0; i <= arcSegments; ++i)
        angles.push_back(-halfAngle + 2.0 * halfAngle * i / arcSegments);
    for (const WalkingCell& cell : walls)
    {
        const double left = static_cast<double>(cell.x) * WallCellSize;
        const double top = static_cast<double>(cell.y) * WallCellSize;
        for (int corner = 0; corner < 4; ++corner)
        {
            const double x = left + (corner % 2) * WallCellSize - enemy.x;
            const double y = top + (corner / 2) * WallCellSize - enemy.y;
            const double angle = std::remainder(std::atan2(y, x) - centerAngle, 2.0 * pi);
            for (double offset : { -cornerOffset, 0.0, cornerOffset })
            {
                const double sample = std::remainder(angle + offset, 2.0 * pi);
                if (sample >= -halfAngle && sample <= halfAngle) angles.push_back(sample);
            }
        }
    }
    std::sort(angles.begin(), angles.end());
    sf::VertexArray area(sf::PrimitiveType::Triangles);
    sf::VertexArray outline(sf::PrimitiveType::LineStrip);
    const bool fullCircle = halfAngle == pi;
    if (!fullCircle) outline.append(sf::Vertex(origin, outlineColor));
    sf::Vector2f previous;
    bool first = true;
    for (double angle : angles)
    {
        const double dx = radius * std::cos(centerAngle + angle);
        const double dy = radius * std::sin(centerAngle + angle);
        const WallSightHit hit = TraceWallSight(walls, enemy.x, enemy.y, dx, dy);
        const sf::Vector2f point = origin + sf::Vector2f{
            static_cast<float>(dx * hit.fraction), static_cast<float>(dy * hit.fraction) };
        if (!first)
        {
            area.append(sf::Vertex(origin, fillColor));
            area.append(sf::Vertex(previous, fillColor));
            area.append(sf::Vertex(point, fillColor));
        }
        outline.append(sf::Vertex(point, outlineColor));
        previous = point;
        first = false;
    }
    if (!fullCircle) outline.append(sf::Vertex(origin, outlineColor));
    target.draw(area);
    target.draw(outline);
}
#endif

/**
 * @brief Main rendering function for the complete game scene.
 * 
 * Renders the complete scene in the following order:
 * 1. Clear the background (dark green: 22, 34, 26)
 * 2. Draw the debug grid (Debug build only)
 * 3. Draw the ground texture and tiles
 * 4. Draw non-NPC map objects
 * 5. Draw trigger glow and debug zones
 * 6. Draw NPCs and player in world-Y order
 * 7. Draw magic effects and weather
 * 8. Optionally draw FPS and debug UI (coordinates and events are Debug-build only)
 * 9. Draw the map-transition overlay (fade-in/fade-out effect)
 * 
 * @param target SFML target used for rendering.
 * @param viewport Current viewport dimensions.
 * @param game Current game state.
 * @param fps Current frames per second for the UI display.
 * @param showFps Whether the FPS display is visible.
 */
inline void RenderGame(sf::RenderTarget& target, const Viewport& viewport, const GameState& game,
                       float fps, bool showFps)
{
    // Clear the background with a dark green forest/rainforest tone.
    target.clear(sf::Color(22, 34, 26));
    const sf::FloatRect windowViewport = target.getView().getViewport();

    static sf::RenderTexture heatScene;
    static sf::Vector2u attemptedHeatSize{};
    static bool heatSizeAttempted = false;
    static bool heatSceneReady = false;
    const sf::Vector2u sceneSize{ static_cast<unsigned int>(viewport.width), static_cast<unsigned int>(viewport.height) };
    const bool heatRequested = game.weather.effectId == "heat" && GetWeatherShader("heat") != nullptr;
    if (heatRequested && (!heatSizeAttempted || sceneSize != attemptedHeatSize))
    {
        attemptedHeatSize = sceneSize;
        heatSizeAttempted = true;
        heatSceneReady = sceneSize.x > 0 && sceneSize.y > 0 && heatScene.resize(sceneSize);
        if (!heatSceneReady)
        {
            std::fprintf(stderr, "Failed to create heat scene texture (%u x %u).\n", sceneSize.x, sceneSize.y);
        }
    }
    const bool renderHeat = heatRequested && heatSceneReady && sceneSize == attemptedHeatSize;
    sf::View worldView;
    worldView.setSize({ static_cast<float>(viewport.width) / GameCameraZoom,
                        static_cast<float>(viewport.height) / GameCameraZoom });
    worldView.setCenter({ static_cast<float>(viewport.width) * 0.5f,
                          static_cast<float>(viewport.height) * 0.5f });
    worldView.setViewport(renderHeat ? sf::FloatRect{ { 0.0f, 0.0f }, { 1.0f, 1.0f } } : windowViewport);
    {
    sf::RenderTarget& sceneTarget = renderHeat ? static_cast<sf::RenderTarget&>(heatScene) : target;
    sceneTarget.setView(worldView);
    sf::RenderTarget& target = sceneTarget;
    if (renderHeat)
    {
        target.clear(sf::Color(22, 34, 26));
    }

#ifdef _DEBUG
    // Debug grid: 32x32-pixel tiles relative to the player's position.
    const int tileSize = 32;
    const int gridOffsetX = static_cast<int>(std::fmod(-game.player.x + game.cameraShake.offsetX, static_cast<float>(tileSize)));
    const int gridOffsetY = static_cast<int>(std::fmod(-game.player.y + game.cameraShake.offsetY, static_cast<float>(tileSize)));

    sf::VertexArray grid(sf::PrimitiveType::Lines);
    const sf::Color gridColor(40, 64, 44);

    for (int x = gridOffsetX; x < viewport.width; x += tileSize)
    {
        grid.append(sf::Vertex({ static_cast<float>(x), 0.0f }, gridColor));
        grid.append(sf::Vertex({ static_cast<float>(x), static_cast<float>(viewport.height) }, gridColor));
    }

    for (int y = gridOffsetY; y < viewport.height; y += tileSize)
    {
        grid.append(sf::Vertex({ 0.0f, static_cast<float>(y) }, gridColor));
        grid.append(sf::Vertex({ static_cast<float>(viewport.width), static_cast<float>(y) }, gridColor));
    }

    target.draw(grid);
#endif

    RenderDefaultGround(target, viewport, game);
    for (const MapObject& object : game.activeMap.objects)
        if (object.type != MapObjectType::Npc) RenderMapObject(target, viewport, game, object);
    RenderTriggerGlow(target, viewport, game);
#ifdef _DEBUG
    RenderTriggerDebug(target, viewport, game);
#endif
    for (const LootDrop& drop : game.lootDrops)
    {
        const sf::Texture* bagTexture = drop.type == LootType::Bag ? GetLootBagTexture() : nullptr;
        RenderLootDrop(target, drop, WorldToScreen(drop.x, drop.y, game, viewport), bagTexture);
    }

    const auto renderPlayer = [&]()
    {
    const float playerSize = static_cast<float>(game.player.size);
    const sf::Vector2f playerPosition{ viewport.width * 0.5f + game.cameraShake.offsetX,
                                       viewport.height * 0.5f + game.cameraShake.offsetY };
    const bool sparkleActive = game.player.sparkleRemaining > 0.0f;
    const float sparkleTime = Player::sparkleDuration - game.player.sparkleRemaining;
    struct PlayerAnimation
    {
        SpriteAnimation animation;
        sf::Texture* texture = nullptr;
        SpriteShadowData shadow;
    };
    static const auto playerAnimations = []
    {
        std::array<PlayerAnimation, std::tuple_size_v<PlayerAnimations>> animations;
        const PlayerAnimations& clips = GetPlayerAnimations();
        for (std::size_t i = 0; i < clips.size(); ++i)
        {
            if (!clips[i]) continue;
            animations[i].animation = *clips[i];
            animations[i].texture = GetCachedTexture(animations[i].animation.texturePath);
            if (animations[i].texture == nullptr)
            {
                std::fprintf(stderr, "Failed to load player sprite sheet: %s\n", animations[i].animation.texturePath.c_str());
                continue;
            }
            animations[i].shadow = BuildSpriteShadowData(animations[i].animation, *animations[i].texture, "player");
        }
        return animations;
    }();
    const std::size_t direction = static_cast<std::size_t>(game.player.direction);
    const std::size_t cardinal = static_cast<std::size_t>(CardinalPlayerDirection(game.player.direction));
    const bool kneeling = game.player.kneeling && game.player.hitRemaining <= 0.0f;
    const std::size_t selectedIndex = game.player.attacking ? 12 + cardinal : game.player.hitRemaining > 0.0f
        ? (game.player.hitBlocked ? PlayerBlockClip : PlayerHitClip) + static_cast<std::size_t>(game.player.hitDirection)
        : kneeling ? PlayerKneelClip + cardinal : game.player.moving ? 4 + direction : cardinal;
    const PlayerAnimation& selected = playerAnimations[selectedIndex];
    if (selected.texture != nullptr)
    {
        static sf::Clock playerAnimationClock;
        static std::size_t previousIndex = 0;
        static PlayerDirection previousDirection = PlayerDirection::Down;
        if (selectedIndex != previousIndex || game.player.direction != previousDirection)
        {
            playerAnimationClock.restart();
            previousIndex = selectedIndex;
            previousDirection = game.player.direction;
        }
        if (game.healingPauseRemaining > 0.0f) playerAnimationClock.stop();
        else playerAnimationClock.start();

        const SpriteAnimation& playerAnimation = selected.animation;
        const std::size_t frameIndex = game.player.attacking
            ? (std::min)(static_cast<std::size_t>(game.player.attackElapsed / playerAnimation.frameDuration), playerAnimation.frames.size() - 1)
            : kneeling ? (std::min)(static_cast<std::size_t>(game.player.kneelElapsed / playerAnimation.frameDuration), playerAnimation.frames.size() - 1)
            : GetAnimationFrameIndex(playerAnimation, playerAnimationClock.getElapsedTime().asSeconds());
        const sf::IntRect& frame = playerAnimation.frames[frameIndex];

        sf::Sprite playerSprite(*selected.texture);
        playerSprite.setTextureRect(frame);
        const float frameHeight = static_cast<float>(frame.size.y);
        const float frameScale = (playerSize / frameHeight) * playerAnimation.scale;
        playerSprite.setOrigin({ static_cast<float>(frame.size.x) * 0.5f, frameHeight * 0.5f });
        playerSprite.setScale({ frameScale, frameScale });
        playerSprite.setPosition(playerPosition);
        DrawSpriteShadow(target, selected.shadow, frameIndex, frame, playerSprite.getPosition(), frameScale, frameScale);
        sf::Shader* sparkleShader = sparkleActive ? GetSparkleAuraShader() : nullptr;
        if (sparkleShader)
        {
            RenderSparkleAura(target, playerPosition, playerSize * playerAnimation.scale * 2.5f, sparkleTime);
            sparkleShader->setUniform("spriteMode", 1);
            sparkleShader->setUniform("time", sparkleTime);
            sparkleShader->setUniform("flash", game.player.hitFlashRemaining / Player::hitFlashDuration);
            target.draw(playerSprite, sparkleShader);
        }
        else DrawSpriteWithHitFlash(target, playerSprite, game.player.hitFlashRemaining, Player::hitFlashDuration);
    }
    else
    {
        // Fallback: a bright bluish-white rectangle when no texture is available.
        sf::RectangleShape player({ playerSize, playerSize });
        player.setFillColor(game.player.hitFlashRemaining > 0.0f ? sf::Color::White : sf::Color(176, 220, 255));
        player.setOrigin({ playerSize * 0.5f, playerSize * 0.5f });
        player.setPosition(playerPosition);

        if (sparkleActive) RenderSparkleAura(target, playerPosition, playerSize * 2.5f, sparkleTime);
        target.draw(player);
    }
    };

    for (const MapObject* character : CharacterRenderOrder(game))
    {
        if (character)
        {
            RenderMapObject(target, viewport, game, *character);
            if (character->frostRemaining > 0.0f && IsNpcAlive(*character))
            {
                float scale = 1.0f;
                if (sf::Texture* texture = GetCachedTexture(character->spritePath))
                    if (const SpriteAnimation* animation = GetNpcAnimation(*character, *texture)) scale = animation->scale;
                RenderIceBlock(target, WorldToScreen(character->x, character->y, game, viewport),
                               112.0f * scale, 1.0f - character->frostRemaining / MapObject::frostDuration);
            }
        }
        else renderPlayer();
    }

    RenderMagicEffects(target, game.magicEffects,
                       game.player.x - game.cameraShake.offsetX,
                       game.player.y - game.cameraShake.offsetY,
                       static_cast<float>(viewport.width), static_cast<float>(viewport.height));
    RenderMagicEffects(target, game.healingEffect,
                       game.player.x - game.cameraShake.offsetX,
                       game.player.y - game.cameraShake.offsetY,
                       static_cast<float>(viewport.width), static_cast<float>(viewport.height));
    }

    sf::View screenView;
    screenView.setSize({ static_cast<float>(viewport.width), static_cast<float>(viewport.height) });
    screenView.setCenter({ static_cast<float>(viewport.width) * 0.5f,
                           static_cast<float>(viewport.height) * 0.5f });
    screenView.setViewport(windowViewport);
    target.setView(screenView);

    const sf::Vector2f worldZero = WorldToScreen(0.0f, 0.0f, game, viewport);
    const sf::Vector2f worldOrigin{ -worldZero.x, -worldZero.y };
    if (renderHeat)
    {
        heatScene.display();
        RenderHeat(target, heatScene, game.weather, static_cast<float>(viewport.width), static_cast<float>(viewport.height),
                   worldOrigin);
    }
    else if (game.weather.effectId != "heat")
    {
        RenderWeather(target, game.weather, static_cast<float>(viewport.width), static_cast<float>(viewport.height), worldOrigin);
    }

    sf::View markerView = worldView;
    markerView.setViewport(windowViewport);
    target.setView(markerView);
    for (const MapObject& npc : game.activeMap.objects)
        RenderEnemyDetectionMarker(target, viewport, game, npc);
    target.setView(screenView);

    RenderDamageNumbers(target, game.damageNumbers,
        game.player.x - game.cameraShake.offsetX, game.player.y - game.cameraShake.offsetY,
        static_cast<float>(viewport.width), static_cast<float>(viewport.height));

#ifdef _DEBUG
    sf::View debugWorldView = worldView;
    debugWorldView.setViewport(windowViewport);
    target.setView(debugWorldView);

    for (const MapObject& object : game.activeMap.objects)
    {
        if (!IsActiveEnemy(object)) continue;
        const sf::Vector2f origin = WorldToScreen(object.x, object.y, game, viewport);
        const auto [forwardX, forwardY] = EnemyFacingVector(object.npcDirection);
        std::vector<WalkingCell> nearbyWalls;
        for (const WalkingCell& cell : game.activeMap.wallCells)
        {
            const double left = static_cast<double>(cell.x) * WallCellSize;
            const double top = static_cast<double>(cell.y) * WallCellSize;
            if (left <= object.x + EnemyDetectionRadius && left + WallCellSize >= object.x - EnemyDetectionRadius &&
                top <= object.y + EnemyDetectionRadius && top + WallCellSize >= object.y - EnemyDetectionRadius)
                nearbyWalls.push_back(cell);
        }
        RenderEnemyVisionArea(target, origin, object, nearbyWalls, EnemyDetectionRadius,
            std::atan2(forwardY, forwardX), EnemyVisionHalfAngle, sf::Color(255, 190, 60, 35), sf::Color(255, 190, 60, 190));
        RenderEnemyVisionArea(target, origin, object, nearbyWalls, EnemyProximityRadius,
            0.0, std::numbers::pi_v<double>, sf::Color(255, 120, 60, 35), sf::Color(255, 120, 60, 190));
    }

    constexpr float side = Player::hitboxSize;
    sf::RectangleShape hitbox({ side, side });
    hitbox.setOrigin({ side * 0.5f, side * 0.5f });
    hitbox.setPosition(WorldToScreen(game.player.x, Player::HitboxCenterY(game.player.y), game, viewport));
    hitbox.setFillColor(sf::Color::Transparent);
    hitbox.setOutlineColor(sf::Color(90, 255, 215));
    hitbox.setOutlineThickness(-1.0f);
    target.draw(hitbox);

    for (const MapObject& object : game.activeMap.objects)
    {
        if (object.type != MapObjectType::Npc || !IsNpcAlive(object)) continue;
        hitbox.setPosition(WorldToScreen(object.x, Player::HitboxCenterY(object.y), game, viewport));
        hitbox.setOutlineColor(object.solid ? sf::Color(255, 170, 90) : sf::Color(150, 150, 150));
        target.draw(hitbox);
    }
    target.setView(screenView);

    constexpr bool showDebug = true;
#else
    constexpr bool showDebug = false;
#endif
    static sf::Font overlayFont;
    static const bool fontLoaded = []
    {
        wchar_t windowsDirectory[MAX_PATH];
        const UINT length = GetWindowsDirectoryW(windowsDirectory, MAX_PATH);
        if (length == 0 || length >= MAX_PATH)
        {
            std::fprintf(stderr, "Failed to locate the Windows font directory for the HUD overlay.\n");
            return false;
        }
        const std::filesystem::path fontDirectory = std::filesystem::path(windowsDirectory) / L"Fonts";
        if (overlayFont.openFromFile(fontDirectory / L"consola.ttf") ||
            overlayFont.openFromFile(fontDirectory / L"arial.ttf"))
        {
            return true;
        }
        std::fprintf(stderr, "Failed to load a font for the HUD overlay.\n");
        return false;
    }();

    if (fontLoaded)
    {
        for (std::size_t i = 0; i < game.coinPickupNotices.size(); ++i)
        {
            const CoinPickupNotice& notice = game.coinPickupNotices[i];
            const float progress = std::clamp(notice.elapsed / CoinPickupNotice::duration, 0.0f, 1.0f);
            const float bounceProgress = progress < 0.5f ? progress / 0.5f :
                progress < 0.8f ? (progress - 0.5f) / 0.3f : (progress - 0.8f) / 0.2f;
            const float bounceHeight = progress < 0.5f ? 24.0f : progress < 0.8f ? 9.0f : 4.0f;
            const float bounce = bounceHeight * 4.0f * bounceProgress * (1.0f - bounceProgress);
            const auto alpha = static_cast<std::uint8_t>(255.0f * (1.0f - progress));
            sf::Text gain(overlayFont, "+" + std::to_string(notice.amount), 18);
            gain.setStyle(sf::Text::Bold);
            gain.setFillColor(sf::Color(255, 224, 110, alpha));
            gain.setOutlineColor(sf::Color(40, 24, 10, alpha));
            gain.setOutlineThickness(1.0f);
            const sf::FloatRect bounds = gain.getLocalBounds();
            gain.setPosition({ viewport.width * 0.5f + game.cameraShake.offsetX * GameCameraZoom -
                                   bounds.position.x - bounds.size.x * 0.5f + static_cast<float>(i) * 24.0f,
                               viewport.height * 0.5f + game.cameraShake.offsetY * GameCameraZoom -
                                   48.0f * GameCameraZoom - bounds.position.y - bounds.size.y -
                                   20.0f * progress - bounce });
            target.draw(gain);
        }
    }

    if (fontLoaded && (showFps || showDebug))
    {
        {
            char overlayBuffer[96];
#ifdef _DEBUG
            if (showFps)
            {
                std::snprintf(overlayBuffer, sizeof(overlayBuffer), "Map: %s   FPS: %.1f", game.activeMap.id.c_str(), fps);
            }
            else
            {
                std::snprintf(overlayBuffer, sizeof(overlayBuffer), "Map: %s", game.activeMap.id.c_str());
            }
#else
            std::snprintf(overlayBuffer, sizeof(overlayBuffer), "FPS: %.1f", fps);
#endif
            sf::Text overlayText(overlayFont, overlayBuffer, 16);
            overlayText.setFillColor(sf::Color(230, 230, 230));
            const sf::FloatRect bounds = overlayText.getLocalBounds();
            overlayText.setPosition({ static_cast<float>(viewport.width) - bounds.size.x - 12.0f, 8.0f });
            target.draw(overlayText);

#ifdef _DEBUG
            char coordinatesBuffer[64];
            std::snprintf(coordinatesBuffer, sizeof(coordinatesBuffer), "X: %.1f  Y: %.1f", game.player.x, game.player.y);
            sf::Text coordinatesText(overlayFont, coordinatesBuffer, 16);
            coordinatesText.setFillColor(sf::Color(230, 230, 230));
            const sf::FloatRect coordinatesTextBounds = coordinatesText.getLocalBounds();
            coordinatesText.setPosition({ static_cast<float>(viewport.width) - coordinatesTextBounds.size.x - 12.0f, 30.0f });
            target.draw(coordinatesText);

            if (!game.lastTriggeredEvent.empty())
            {
                std::string triggerLine = "Trigger: " + game.lastTriggeredEvent;
                sf::Text triggerText(overlayFont, triggerLine, 16);
                triggerText.setFillColor(sf::Color(255, 230, 140));
                triggerText.setPosition({ 12.0f, 8.0f });
                target.draw(triggerText);
            }
#endif
        }
    }

    if (fontLoaded && !game.itemPickupNotices.empty())
    {
        const ItemPickupNotice& notice = game.itemPickupNotices.front();
        sf::Texture* texture = nullptr;
        if (!notice.iconLoadFailed)
        {
            texture = GetCachedTexture(notice.icon);
            if (!texture)
            {
                std::cerr << "Failed to load item pickup icon: " << notice.icon << '\n';
                notice.iconLoadFailed = true;
            }
        }
        const std::string message = notice.name + " erhalten";
        sf::Text text(overlayFont, sf::String::fromUtf8(message.begin(), message.end()), 20);
        text.setFillColor(sf::Color::White);
        const float maxTextWidth = (std::max)(1.0f, static_cast<float>(viewport.width) - 116.0f);
        const sf::FloatRect bounds = text.getLocalBounds();
        const float scale = bounds.size.x > maxTextWidth ? maxTextWidth / bounds.size.x : 1.0f;
        text.setScale({ scale, scale });
        const float textWidth = bounds.size.x * scale;
        const float panelWidth = textWidth + 76.0f;
        const float panelX = (static_cast<float>(viewport.width) - panelWidth) * 0.5f;
        sf::RectangleShape panel({ panelWidth, 56.0f });
        panel.setPosition({ panelX, 50.0f });
        panel.setFillColor(sf::Color(18, 24, 35, 225));
        panel.setOutlineColor(sf::Color(199, 186, 128));
        panel.setOutlineThickness(1.0f);
        target.draw(panel);
        text.setPosition({ panelX + 14.0f - bounds.position.x * scale,
                           78.0f - (bounds.position.y + bounds.size.y * 0.5f) * scale });
        target.draw(text);
        if (texture)
        {
            const auto size = texture->getSize();
            const float iconScale = 36.0f / static_cast<float>((std::max)(size.x, size.y));
            sf::Sprite icon(*texture);
            icon.setScale({ iconScale, iconScale });
            icon.setPosition({ panelX + 28.0f + textWidth + (36.0f - size.x * iconScale) * 0.5f,
                               60.0f + (36.0f - size.y * iconScale) * 0.5f });
            target.draw(icon);
        }
    }

    constexpr float barWidth = 224.0f;
    constexpr float barHeight = 18.0f;
    constexpr float barInset = 4.0f;
    const auto drawResourceBar = [&](float y, float ratio, int value, int maximum, sf::Color color, sf::Color outline)
    {
        sf::RectangleShape frame({ barWidth, barHeight });
        frame.setPosition({ 16.0f, y });
        frame.setFillColor(sf::Color(18, 24, 35, 220));
        frame.setOutlineColor(outline);
        frame.setOutlineThickness(1.0f);
        target.draw(frame);

        sf::RectangleShape fill({ (barWidth - 2.0f * barInset) * ratio, barHeight - 2.0f * barInset });
        fill.setPosition({ 16.0f + barInset, y + barInset });
        fill.setFillColor(color);
        target.draw(fill);

        if (fontLoaded)
        {
            char buffer[32];
            std::snprintf(buffer, sizeof(buffer), "%d / %d", value, maximum);
            sf::Text text(overlayFont, buffer, 14);
            text.setFillColor(sf::Color::White);
            text.setOutlineColor(sf::Color(18, 24, 35));
            text.setOutlineThickness(1.0f);
            const sf::FloatRect bounds = text.getLocalBounds();
            text.setPosition({ 16.0f + (barWidth - bounds.size.x) * 0.5f - bounds.position.x,
                               y + (barHeight - bounds.size.y) * 0.5f - bounds.position.y });
            target.draw(text);
        }
    };
    const float staminaY = static_cast<float>(viewport.height) - barHeight - 16.0f;
    const float staminaRatio = std::clamp(game.player.stamina / Player::maxStamina, 0.0f, 1.0f);
    const sf::Color standardOutline(199, 186, 128);
    drawResourceBar(staminaY, staminaRatio, static_cast<int>(std::lround(staminaRatio * Player::maxStamina)),
                    static_cast<int>(Player::maxStamina), sf::Color(226, 180, 62), standardOutline);
    const int health = std::clamp(game.player.health, 0, Player::maxHealth);
    const float healthRatio = static_cast<float>(health) / Player::maxHealth;
    const float healthY = staminaY - barHeight - 6.0f;
    const sf::Color healthColor = HealthBarColor(healthRatio, game.healthWarningTime);
    drawResourceBar(healthY, healthRatio, health, Player::maxHealth, healthColor,
                    healthRatio < 0.2f ? healthColor : standardOutline);
    if (fontLoaded && game.player.blockNoticeRemaining > 0.0f)
    {
        sf::Text notice(overlayFont, "Blocked " + std::to_string(game.player.blockedAmount), 14);
        notice.setFillColor(sf::Color(255, 224, 110));
        notice.setOutlineColor(sf::Color(18, 24, 35));
        notice.setOutlineThickness(1.0f);
        const sf::FloatRect bounds = notice.getLocalBounds();
        notice.setPosition({ 16.0f + barWidth + 10.0f,
                             healthY + (barHeight - bounds.size.y) * 0.5f - bounds.position.y });
        target.draw(notice);
    }
    const float coinY = healthY - 24.0f;
    const auto drawCoinPart = [&](float x, float y, float width, float height, sf::Color color)
    {
        sf::RectangleShape part({ width, height });
        part.setPosition({ 16.0f + x, coinY + y });
        part.setFillColor(color);
        target.draw(part);
    };
    const sf::Color coinOutline(91, 52, 16);
    drawCoinPart(4.0f, 0.0f, 8.0f, 16.0f, coinOutline);
    drawCoinPart(2.0f, 2.0f, 12.0f, 12.0f, coinOutline);
    drawCoinPart(0.0f, 4.0f, 16.0f, 8.0f, coinOutline);
    drawCoinPart(4.0f, 2.0f, 8.0f, 12.0f, sf::Color(237, 177, 42));
    drawCoinPart(2.0f, 4.0f, 12.0f, 8.0f, sf::Color(237, 177, 42));
    drawCoinPart(4.0f, 3.0f, 6.0f, 2.0f, sf::Color(255, 232, 137));
    drawCoinPart(5.0f, 6.0f, 2.0f, 5.0f, sf::Color(255, 224, 112));
    drawCoinPart(9.0f, 6.0f, 2.0f, 5.0f, sf::Color(187, 116, 22));
    drawCoinPart(6.0f, 12.0f, 5.0f, 1.0f, sf::Color(187, 116, 22));

    if (fontLoaded)
    {
        sf::Text value(overlayFont, std::to_string(game.player.coins), 16);
        const sf::FloatRect bounds = value.getLocalBounds();
        value.setPosition({ 38.0f, coinY + (16.0f - bounds.size.y) * 0.5f - bounds.position.y });
        value.setOutlineColor(sf::Color(18, 24, 35));
        value.setOutlineThickness(1.0f);
        const float flash = game.coinPickupNotices.empty() ? 0.0f :
            std::clamp(1.0f - game.coinPickupNotices.back().elapsed / CoinPickupNotice::flashDuration, 0.0f, 1.0f);
        value.setFillColor(sf::Color(255, static_cast<std::uint8_t>(224 + 31 * flash),
                                     static_cast<std::uint8_t>(110 + 145 * flash)));
        target.draw(value);

        float noticeX = value.findCharacterPos(value.getString().getSize()).x + 8.0f;
        for (const CoinPickupNotice& notice : game.coinPickupNotices)
        {
            const float progress = std::clamp(notice.elapsed / CoinPickupNotice::duration, 0.0f, 1.0f);
            sf::Text gain(overlayFont, "+" + std::to_string(notice.amount), 16);
            gain.setFillColor(sf::Color(255, 235, 125, static_cast<std::uint8_t>(255 * (1.0f - progress))));
            gain.setOutlineColor(sf::Color(18, 24, 35, static_cast<std::uint8_t>(255 * (1.0f - progress))));
            gain.setOutlineThickness(1.0f);
            gain.setPosition({ noticeX, value.getPosition().y - 28.0f * progress });
            target.draw(gain);
            noticeX = gain.findCharacterPos(gain.getString().getSize()).x + 6.0f;
        }
    }

    // Map-transition overlay (fade-in or fade-out effect).
    if (game.mapTransition.phase != MapTransitionPhase::None)
    {
        const float duration = game.mapTransition.duration > 0.0f ? game.mapTransition.duration : 0.001f;
        const float progress = std::clamp(game.mapTransition.timer / duration, 0.0f, 1.0f);
        // Fade-out: alpha 0 → 1 (darker); fade-in: alpha 1 → 0 (lighter).
        const float alphaFactor = game.mapTransition.phase == MapTransitionPhase::FadeOut ? progress : (1.0f - progress);
        const auto alpha = static_cast<std::uint8_t>(std::clamp(alphaFactor * 255.0f, 0.0f, 255.0f));

        sf::RectangleShape fadeOverlay({ static_cast<float>(viewport.width), static_cast<float>(viewport.height) });
        fadeOverlay.setPosition({ 0.0f, 0.0f });
        fadeOverlay.setFillColor(sf::Color(0, 0, 0, alpha)); // Black overlay with variable opacity.
        target.draw(fadeOverlay);
    }
}
