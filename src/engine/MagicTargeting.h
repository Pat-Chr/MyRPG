#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include "GameRenderer.h"

class MagicTargeting
{
public:
	bool Begin(const GameState& game, const Viewport& viewport, const MagicEffectDefinition& spell)
	{
		std::vector<std::size_t> visible;
		if (spell.category == MagicTargetCategory::Attack)
		{
			sf::View worldView;
			worldView.setSize({ viewport.width / GameCameraZoom, viewport.height / GameCameraZoom });
			worldView.setCenter({ viewport.width * 0.5f, viewport.height * 0.5f });
			for (std::size_t i = 0; i < game.activeMap.objects.size(); ++i)
			{
				const auto& npc = game.activeMap.objects[i];
				if (npc.type == MapObjectType::Npc && npc.enemy && IsNpcAlive(npc) &&
					IsMapObjectVisible(worldView, viewport, game, npc)) visible.push_back(i);
			}
			if (visible.empty()) return false;
			std::stable_sort(visible.begin(), visible.end(), [&](std::size_t a, std::size_t b)
			{
				const auto& left = game.activeMap.objects[a];
				const auto& right = game.activeMap.objects[b];
				return left.x == right.x ? left.y < right.y : left.x < right.x;
			});
		}
		spellId = spell.id;
		category = spell.category;
		targets = std::move(visible);
		selected = 0;
		elapsed = 0.0f;
		active = true;
		return true;
	}

	void Cancel() { active = false; }
	bool IsActive() const { return active; }
	const std::string& SpellId() const { return spellId; }
	void Move(int direction)
	{
		if (!active || targets.empty() || direction == 0) return;
		selected = direction < 0 ? (selected + targets.size() - 1) % targets.size() : (selected + 1) % targets.size();
	}
	void Update(float deltaTime)
	{
		if (active && deltaTime > 0.0f) elapsed = std::fmod(elapsed + deltaTime, 0.8f);
	}
	std::optional<sf::Vector2f> Position(const GameState& game) const
	{
		if (!active) return std::nullopt;
		if (category == MagicTargetCategory::Helper) return sf::Vector2f{ game.player.x, game.player.y };
		if (selected >= targets.size() || targets[selected] >= game.activeMap.objects.size()) return std::nullopt;
		const auto& npc = game.activeMap.objects[targets[selected]];
		if (npc.type != MapObjectType::Npc || !npc.enemy || !IsNpcAlive(npc)) return std::nullopt;
		return sf::Vector2f{ npc.x, npc.y };
	}
	MapObject* Enemy(GameState& game) const
	{
		if (!active || category != MagicTargetCategory::Attack || !Position(game)) return nullptr;
		return &game.activeMap.objects[targets[selected]];
	}
	void Draw(sf::RenderTarget& target, const GameState& game, const Viewport& viewport) const
	{
		const auto position = Position(game);
		if (!position) return;
		float halfHeight = 32.0f;
		if (category == MagicTargetCategory::Attack)
		{
			const auto& npc = game.activeMap.objects[targets[selected]];
			if (sf::Texture* texture = GetCachedTexture(npc.spritePath))
				if (const SpriteAnimation* animation = GetNpcAnimation(npc, *texture)) halfHeight *= animation->scale;
		}
		const float jump = 10.0f * std::abs(std::sin(elapsed * std::numbers::pi_v<float> / 0.8f));
		const float x = viewport.width * 0.5f + (position->x - game.player.x + game.cameraShake.offsetX) * GameCameraZoom;
		const float y = viewport.height * 0.5f + (position->y - game.player.y - halfHeight + game.cameraShake.offsetY) * GameCameraZoom - 12.0f - jump;
		sf::ConvexShape arrow(3);
		arrow.setPoint(0, { -12.0f, -20.0f });
		arrow.setPoint(1, { 12.0f, -20.0f });
		arrow.setPoint(2, { 0.0f, 0.0f });
		arrow.setPosition({ (std::clamp)(x, 15.0f, viewport.width - 15.0f), (std::clamp)(y, 22.0f, viewport.height - 2.0f) });
		arrow.setFillColor(category == MagicTargetCategory::Attack ? sf::Color(245, 60, 55) : sf::Color(65, 165, 255));
		arrow.setOutlineThickness(2.0f);
		arrow.setOutlineColor(sf::Color(20, 20, 25));
		target.draw(arrow);
	}

private:
	std::string spellId;
	MagicTargetCategory category = MagicTargetCategory::Helper;
	std::vector<std::size_t> targets;
	std::size_t selected = 0;
	float elapsed = 0.0f;
	bool active = false;
};
