#pragma once

#include <SFML/Graphics.hpp>

#include <array>

#include "MenuFont.h"

class PauseMenu
{
public:
	enum class Action { None, Load, Settings, MainMenu };

	// Loads the menu font on first use and opens the pause overlay.
	bool Open()
	{
		if (!fontLoaded)
		{
			fontLoaded = LoadMenuFont(font);
			if (!fontLoaded)
			{
				return false;
			}
		}

		open = true;
		return true;
	}

	// Closes the overlay and resets its highlighted item.
	void Close() { open = false; selected = 0; }

	// Returns whether the pause overlay is currently active.
	bool IsOpen() const { return open; }

	// Updates selection or returns the action chosen with the keyboard.
	Action HandleKey(sf::Keyboard::Key key)
	{
		if (key == sf::Keyboard::Key::Escape)
		{
			Close();
			return Action::None;
		}
		if (key == sf::Keyboard::Key::Up || key == sf::Keyboard::Key::Down)
		{
			const int step = key == sf::Keyboard::Key::Up ? static_cast<int>(Buttons.size()) - 1 : 1;
			selected = (selected + step) % static_cast<int>(Buttons.size());
		}
		else if (key == sf::Keyboard::Key::Enter || key == sf::Keyboard::Key::Space)
		{
			return Buttons[static_cast<std::size_t>(selected)].action;
		}
		return Action::None;
	}

	// Selects and returns the action under the pointer, if any.
	Action HandleClick(sf::Vector2f position, sf::Vector2u resolution)
	{
		for (std::size_t index = 0; index < Buttons.size(); ++index)
		{
			if (ButtonBounds(index, resolution).contains(position))
			{
				selected = static_cast<int>(index);
				return Buttons[index].action;
			}
		}
		return Action::None;
	}

	// Draws the dimmed game overlay and pause-menu buttons.
	void Draw(sf::RenderTarget& target, sf::Vector2u resolution) const
	{
		const float width = static_cast<float>(resolution.x);
		const float height = static_cast<float>(resolution.y);
		sf::RectangleShape overlay({ width, height });
		overlay.setFillColor(sf::Color(0, 0, 0, 170));
		target.draw(overlay);

		sf::RectangleShape panel({ 420.0f, 340.0f });
		panel.setOrigin({ 210.0f, 170.0f });
		panel.setPosition({ width * 0.5f, height * 0.5f });
		panel.setFillColor(sf::Color(35, 40, 35));
		panel.setOutlineThickness(2.0f);
		panel.setOutlineColor(sf::Color(190, 170, 120));
		target.draw(panel);

		sf::Text title(font, "Pause", 32);
		title.setPosition({ width * 0.5f - 180.0f, height * 0.5f - 140.0f });
		target.draw(title);
		for (std::size_t index = 0; index < Buttons.size(); ++index)
		{
			const sf::FloatRect bounds = ButtonBounds(index, resolution);
			sf::RectangleShape button(bounds.size);
			button.setPosition(bounds.position);
			button.setFillColor(index == static_cast<std::size_t>(selected) ?
				sf::Color(72, 81, 65, 235) : sf::Color(28, 35, 32, 235));
			button.setOutlineThickness(2.0f);
			button.setOutlineColor(index == static_cast<std::size_t>(selected) ?
				sf::Color(255, 220, 140) : sf::Color(160, 150, 115));
			target.draw(button);

			sf::Text label(font, Buttons[index].label, 24);
			const sf::FloatRect textBounds = label.getLocalBounds();
			label.setOrigin({ textBounds.position.x + textBounds.size.x * 0.5f,
				textBounds.position.y + textBounds.size.y * 0.5f });
			label.setPosition({ bounds.position.x + bounds.size.x * 0.5f,
				bounds.position.y + bounds.size.y * 0.5f });
			target.draw(label);
		}

		sf::Text instructions(font, L"Hoch / Runter: Auswahl; Enter / Klick: Auswählen\nEsc: Zurück zum Spiel", 17);
		instructions.setPosition({ width * 0.5f - 180.0f, height * 0.5f + 112.0f });
		target.draw(instructions);
	}

private:
	struct MenuButton { const wchar_t* label; Action action; };
	static constexpr std::array<MenuButton, 3> Buttons = {{
		{ L"Spiel laden", Action::Load },
		{ L"Einstellungen", Action::Settings },
		{ L"Zum Hauptmenü", Action::MainMenu }
	}};

	static sf::FloatRect ButtonBounds(std::size_t index, sf::Vector2u resolution)
	{
		return { { static_cast<float>(resolution.x) * 0.5f - 170.0f,
			static_cast<float>(resolution.y) * 0.5f - 75.0f + static_cast<float>(index) * 60.0f }, { 340.0f, 48.0f } };
	}

	sf::Font font;
	int selected = 0;
	bool fontLoaded = false;
	bool open = false;
};
