#pragma once

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <string>
#include <vector>

#include "Inventory.h"
#include "MenuFont.h"

class InventoryMenu
{
public:
	bool Open(const std::vector<std::string>& inventory, std::string& error)
	{
		if (!fontLoaded && !(fontLoaded = LoadMenuFont(font))) { error = "Die Inventarschrift konnte nicht geladen werden."; return false; }
		std::vector<Entry> loaded;
		for (const auto& id : inventory)
		{
			auto found = std::find_if(loaded.begin(), loaded.end(), [&](const Entry& entry) { return entry.item.id == id; });
			if (found != loaded.end()) { ++found->count; continue; }
			Entry entry;
			if (!LoadItemDefinition(id, entry.item, error)) return false;
			if (!entry.texture.loadFromFile(entry.item.icon)) { error = "Item-Bild kann nicht geladen werden: " + entry.item.icon; return false; }
			loaded.push_back(std::move(entry));
		}
		entries = std::move(loaded);
		selected = 0;
		offset = 0;
		detailOffset = 0;
		open = true;
		return true;
	}
	void Close() { open = false; }
	bool IsOpen() const { return open; }
	void HandleKey(sf::Keyboard::Key key)
	{
		if (key == sf::Keyboard::Key::I || key == sf::Keyboard::Key::Escape) { Close(); return; }
		if (entries.empty()) return;
		const auto previous = selected;
		if (key == sf::Keyboard::Key::Up && selected > 0) --selected;
		if (key == sf::Keyboard::Key::Down && selected + 1 < entries.size()) ++selected;
		if (selected != previous) detailOffset = 0;
		const auto lineCount = DetailLines(entries[selected].item).size();
		if (key == sf::Keyboard::Key::Left && detailOffset > 0) --detailOffset;
		if (key == sf::Keyboard::Key::Right && detailOffset + DetailRows < lineCount) ++detailOffset;
		if (selected < offset) offset = selected;
		if (selected >= offset + VisibleRows) offset = selected - VisibleRows + 1;
	}
	void HandleClick(sf::Vector2f position)
	{
		if (position.x < 160 || position.x >= 570 || position.y < 240 || position.y >= 240 + VisibleRows * 45) return;
		const auto index = offset + static_cast<std::size_t>((position.y - 240) / 45);
		if (index < entries.size() && selected != index) { selected = index; detailOffset = 0; }
	}
	void Draw(sf::RenderTarget& target, sf::Vector2u resolution) const
	{
		sf::RectangleShape overlay({ static_cast<float>(resolution.x), static_cast<float>(resolution.y) });
		overlay.setFillColor(sf::Color(0, 0, 0, 180)); target.draw(overlay);
		sf::RectangleShape panel({ 1000, 700 }); panel.setPosition({ 140, 130 });
		panel.setFillColor(sf::Color(35, 40, 35)); panel.setOutlineThickness(2); panel.setOutlineColor(sf::Color(190, 170, 120)); target.draw(panel);
		DrawText(target, "Inventar", 165, 155, 32);
		DrawText(target, "Gegenstände", 165, 205, 20);
		DrawText(target, "Beschreibung und Eigenschaften", 600, 205, 20);
		if (entries.empty()) DrawText(target, "Das Inventar ist leer.", 165, 250, 20);
		for (std::size_t i = offset; i < entries.size() && i < offset + VisibleRows; ++i)
		{
			const float y = 240.0f + static_cast<float>(i - offset) * 45.0f;
			sf::RectangleShape row({ 410, 40 }); row.setPosition({ 160, y });
			row.setFillColor(i == selected ? sf::Color(72, 81, 65) : sf::Color(28, 35, 32)); target.draw(row);
			DrawText(target, entries[i].item.name + "  x" + std::to_string(entries[i].count), 170, y + 6, 20);
		}
		if (!entries.empty())
		{
			const auto& entry = entries[selected];
			sf::Sprite icon(entry.texture); const auto size = entry.texture.getSize();
			icon.setPosition({ 600, 245 }); icon.setScale({ 64.0f / size.x, 64.0f / size.y }); target.draw(icon);
			DrawText(target, entry.item.name, 680, 245, 23);
			DrawText(target, "Typ: " + entry.item.type, 680, 280, 18);
			const auto lines = DetailLines(entry.item);
			for (std::size_t i = detailOffset; i < lines.size() && i < detailOffset + DetailRows; ++i)
			{
				sf::Text line(font, lines[i], 18);
				line.setPosition({ 600, 330.0f + static_cast<float>(i - detailOffset) * 25.0f });
				target.draw(line);
			}
		}
		DrawText(target, "Hoch / Runter: Auswahl   |   Links / Rechts: Details   |   I / Esc: Schließen", 165, 780, 18);
	}
private:
	struct Entry { ItemDefinition item; sf::Texture texture; std::size_t count = 1; };
	static constexpr std::size_t VisibleRows = 10;
	static constexpr std::size_t DetailRows = 17;
	std::vector<sf::String> DetailLines(const ItemDefinition& item) const
	{
		std::vector<std::string> values{ item.description, "", "Eigenschaften:" };
		for (auto it = item.properties.begin(); it != item.properties.end(); ++it)
			values.push_back(it.key() + ": " + (it.value().is_string() ? it.value().get<std::string>() : it.value().dump()));
		std::vector<sf::String> lines;
		for (const auto& value : values)
		{
			const sf::String source = sf::String::fromUtf8(value.begin(), value.end());
			sf::String line;
			for (std::size_t i = 0; i < source.getSize(); ++i)
			{
				const auto ch = source[i];
				if (ch == U'\n') { lines.push_back(line); line.clear(); continue; }
				sf::String candidate = line + ch;
				sf::Text measure(font, candidate, 18);
				if (!line.isEmpty() && measure.getLocalBounds().size.x > 500.0f)
				{
					lines.push_back(line);
					line.clear();
				}
				line += ch;
			}
			lines.push_back(line);
		}
		return lines;
	}
	void DrawText(sf::RenderTarget& target, const std::string& value, float x, float y, unsigned size) const
	{
		sf::Text text(font, sf::String::fromUtf8(value.begin(), value.end()), size);
		text.setPosition({ x, y }); target.draw(text);
	}
	sf::Font font;
	std::vector<Entry> entries;
	std::size_t selected = 0, offset = 0, detailOffset = 0;
	bool fontLoaded = false, open = false;
};
