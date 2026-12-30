#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <numbers>
#include <string>
#include <unordered_map>

#include "MagicWheel.h"
#include "MenuFont.h"

class MagicWheelRenderer
{
public:
	bool Initialize(const std::vector<MagicEffectDefinition>& definitions, std::string& error)
	{
		if (fontLoaded) return true;
		if (!LoadMenuFont(font))
		{
			error = "Die Schrift für das Zauberrad konnte nicht geladen werden.";
			return false;
		}
		for (const auto& definition : definitions)
		{
			const auto path = std::filesystem::path("Assets/Shaders/Effects/Icons") / (definition.id + ".png");
			auto [entry, inserted] = icons.try_emplace(definition.id);
			if (inserted && !entry->second.loadFromFile(path))
			{
				std::fprintf(stderr, "Magic wheel icon could not be loaded: %s\n", path.string().c_str());
				icons.erase(entry);
			}
		}
		fontLoaded = true;
		return true;
	}

	void Draw(sf::RenderTarget& target, const MagicWheel& wheel, sf::Vector2f center) const
	{
		if (!wheel.IsOpen() || !fontLoaded) return;
		const auto& spells = wheel.Spells();
		constexpr float ringRadius = 150.0f;
		const float slotRadius = spells.size() < 2 ? 43.0f : (std::min)(43.0f,
			135.0f * std::sin(std::numbers::pi_v<float> / static_cast<float>(spells.size())));
		for (std::size_t offset = 0; offset < spells.size(); ++offset)
		{
			const std::size_t index = (wheel.SelectedIndex() + offset) % spells.size();
			const float angle = 2.0f * std::numbers::pi_v<float> *
				(static_cast<float>(offset) + wheel.RotationOffset()) / static_cast<float>(spells.size());
			const sf::Vector2f position{ center.x + std::sin(angle) * ringRadius,
				center.y - std::cos(angle) * ringRadius };
			const bool selected = offset == 0 && !wheel.IsRotating();
			sf::CircleShape slot(slotRadius);
			slot.setOrigin({ slotRadius, slotRadius });
			slot.setPosition(position);
			slot.setFillColor(selected ? sf::Color(72, 81, 65, 240) : sf::Color(35, 40, 35, 230));
			slot.setOutlineThickness(selected ? 3.0f : 1.5f);
			slot.setOutlineColor(selected ? sf::Color(255, 220, 140) : sf::Color(190, 170, 120));
			target.draw(slot);

			const auto& name = spells[index];
			const auto icon = icons.find(name);
			if (icon != icons.end())
			{
				sf::Sprite sprite(icon->second);
				const auto size = icon->second.getSize();
				sprite.setOrigin({ size.x * 0.5f, size.y * 0.5f });
				sprite.setPosition(position);
				sprite.setScale({ slotRadius * 1.45f / size.x, slotRadius * 1.45f / size.y });
				target.draw(sprite);
			}
			else
			{
				sf::Text label(font, sf::String::fromUtf8(name.begin(), name.end()), 16);
				const auto bounds = label.getLocalBounds();
				const float scale = bounds.size.x > 0.0f ? (std::min)(1.0f, slotRadius * 1.6f / bounds.size.x) : 1.0f;
				label.setScale({ scale, scale });
				label.setOrigin({ bounds.position.x + bounds.size.x * 0.5f, bounds.position.y + bounds.size.y * 0.5f });
				label.setPosition(position);
				target.draw(label);
			}
		}
		if (!wheel.IsRotating())
		{
			const auto& name = spells[wheel.SelectedIndex()];
			const auto* definition = FindMagicEffectDefinition(name);
			const std::string text = name + (definition && definition->category == MagicTargetCategory::Attack ? " (Attack)" : " (Helper)");
			sf::Text label(font, sf::String::fromUtf8(text.begin(), text.end()), 18);
			const auto bounds = label.getLocalBounds();
			label.setOrigin({ bounds.position.x + bounds.size.x * 0.5f, bounds.position.y + bounds.size.y });
			label.setPosition({ center.x, center.y - ringRadius - slotRadius - 8.0f });
			target.draw(label);
		}
	}

private:
	sf::Font font;
	std::unordered_map<std::string, sf::Texture> icons;
	bool fontLoaded = false;
};
