#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

#include "MagicWheel.h"
#include "MenuFont.h"

class MagicWheelRenderer
{
public:
	bool Initialize(std::string& error)
	{
		if (fontLoaded) return true;
		if (!LoadMenuFont(font))
		{
			error = "Die Schrift für das Zauberrad konnte nicht geladen werden.";
			return false;
		}
		fontLoaded = true;
		return true;
	}

	void Draw(sf::RenderTarget& target, const MagicWheel& wheel, sf::Vector2f center) const
	{
		if (!wheel.IsOpen() || !fontLoaded) return;
		const auto& spells = wheel.Spells();
		constexpr float ringRadius = 150.0f;
		constexpr float slotRadius = 43.0f;
		for (std::size_t offset = 0; offset < spells.size(); ++offset)
		{
			const std::size_t index = (wheel.SelectedIndex() + offset) % spells.size();
			const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(offset) /
				static_cast<float>(spells.size());
			const sf::Vector2f position{ center.x + std::sin(angle) * ringRadius,
				center.y - std::cos(angle) * ringRadius };
			const bool selected = offset == 0;
			sf::CircleShape slot(slotRadius);
			slot.setOrigin({ slotRadius, slotRadius });
			slot.setPosition(position);
			slot.setFillColor(selected ? sf::Color(72, 81, 65, 240) : sf::Color(35, 40, 35, 230));
			slot.setOutlineThickness(selected ? 3.0f : 2.0f);
			slot.setOutlineColor(selected ? sf::Color(255, 220, 140) : sf::Color(190, 170, 120));
			target.draw(slot);

			const auto& name = spells[index];
			sf::Text label(font, sf::String::fromUtf8(name.begin(), name.end()), 16);
			const auto bounds = label.getLocalBounds();
			if (bounds.size.x > slotRadius * 1.7f)
				label.setScale({ slotRadius * 1.7f / bounds.size.x, 1.0f });
			label.setOrigin({ bounds.position.x + bounds.size.x * 0.5f,
				bounds.position.y + bounds.size.y * 0.5f });
			label.setPosition(position);
			target.draw(label);
		}
	}

private:
	sf::Font font;
	bool fontLoaded = false;
};
