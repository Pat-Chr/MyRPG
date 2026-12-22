#pragma once

#include "../BuildConfig.h"

#ifdef MYRPG_MAP_EDITOR
#include <Windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <SFML/Graphics.hpp>
#include <SFML/Window/Keyboard.hpp>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <nlohmann/json.hpp>

#include "AssetBrowser.h"
#include "MapDocument.h"
#include "../engine/DialogueLoader.h"
#include "../engine/GameEngine.h"
#include "../engine/GameRenderer.h"
#include "../engine/MenuFont.h"

#pragma comment(lib, "Comdlg32.lib")
#pragma comment(lib, "Shell32.lib")

class MapEditor
{
public:
	// Runs the editor alongside the paused game window and applies editor actions to the game state.
	void Run(sf::RenderWindow& gameWindow, GameState& game, const std::function<bool()>& confirmGameClose)
	{
		sf::Font font;
		if (!LoadMenuFont(font))
		{
			MessageBoxW(gameWindow.getNativeHandle(), L"Die Editorschrift konnte nicht geladen werden.", L"Map-Editor", MB_OK | MB_ICONERROR);
			return;
		}
		sf::RenderWindow window(sf::VideoMode({ 1280u, 800u }), "MyRPG Map-Editor", sf::Style::Titlebar | sf::Style::Resize | sf::Style::Close);
		window.setFramerateLimit(60);
		window.setKeyRepeatEnabled(false);
		owner = window.getNativeHandle();
		std::error_code ec;
		root = std::filesystem::current_path(ec);
		if (ec)
		{
			Error("Spielordner konnte nicht ermittelt werden: " + ec.message());
			return;
		}
		RefreshAssets();
		spawn = { game.player.x, game.player.y };
		camera = spawn;
		if (!game.activeMapPath.empty())
		{
			std::string error;
			if (!document.Load(root / game.activeMapPath, error)) Error(error);
		}
		else Error("Die aktuelle Ersatzkarte ist keine gespeicherte Kartendatei. Bitte eine Karte oeffnen oder neu anlegen.");
		sf::Clock panClock;
		while (window.isOpen() && gameWindow.isOpen())
		{
			while (const std::optional event = gameWindow.pollEvent())
			{
				if (event->is<sf::Event::Closed>() && ConfirmEditorClose() && confirmGameClose())
				{
					gameWindow.close();
					return;
				}
			}
			while (const std::optional event = window.pollEvent())
			{
				if (event->is<sf::Event::Closed>())
				{
					if (ConfirmEditorClose()) window.close();
				}
				else if (event->is<sf::Event::FocusLost>()) { wallDragActive = false; lastWallPosition.reset(); }
				else if (const auto* key = event->getIf<sf::Event::KeyPressed>()) HandleKey(key->code, window);
				else if (const auto* text = event->getIf<sf::Event::TextEntered>())
				{
					if (renameTriggerOpen)
					{
						if (text->unicode == 8 && !triggerNameInput.empty()) triggerNameInput.pop_back();
						else if (text->unicode >= 32 && text->unicode < 127 && triggerNameInput.size() < 64) triggerNameInput += static_cast<char>(text->unicode);
					}
					else if (healthInputOpen)
					{
						if (text->unicode == 8 && !healthInput.empty()) healthInput.pop_back();
						else if (text->unicode >= '0' && text->unicode <= '9' && healthInput.size() < 10) healthInput += static_cast<char>(text->unicode);
					}
					else if (renameNpcOpen)
					{
						if (text->unicode == 8 && !npcNameInput.isEmpty()) npcNameInput.erase(npcNameInput.getSize() - 1);
						else if (text->unicode >= 32 && text->unicode != 127 && text->unicode <= 0x10ffff &&
							!(text->unicode >= 0xd800 && text->unicode <= 0xdfff) && npcNameInput.getSize() < 32)
							npcNameInput += text->unicode;
					}
				}
				else if (const auto* button = event->getIf<sf::Event::MouseButtonPressed>()) HandlePress(*button, window, game);
				else if (const auto* button = event->getIf<sf::Event::MouseButtonReleased>())
				{
					if (button->button == sf::Mouse::Button::Left) { draggingObject = false; draggingTrigger = false; creatingTrigger = false; resizeEdges = 0; placementDragActive = false; hasLastPlacementPosition = false; wallDragActive = false; lastWallPosition.reset(); }
					if (button->button == sf::Mouse::Button::Middle) panning = false;
				}
				else if (const auto* move = event->getIf<sf::Event::MouseMoved>())
				{
					const sf::Vector2f position = EditorPosition(window, move->position);
					if (panning)
					{
						camera.x -= (position.x - lastMouse.x) / zoom;
						camera.y -= (position.y - lastMouse.y) / zoom;
						lastMouse = position;
					}
					else if (draggingObject && selectedObject < document.map.objects.size())
					{
						const sf::Vector2f pos = WorldPosition(window, move->position);
						MapObject& object = document.map.objects[selectedObject];
						object.x = object.type == MapObjectType::Scenery || object.type == MapObjectType::Ground ? SnapToGrid(pos.x, 64.0f) : pos.x;
						object.y = object.type == MapObjectType::Scenery || object.type == MapObjectType::Ground ? SnapToGrid(pos.y, 64.0f) : pos.y;
						document.dirty = true;
					}
					else if (resizeEdges && TriggerPanelVisible())
					{
						ResizeTrigger(WorldPosition(window, move->position));
					}
					else if ((draggingTrigger || creatingTrigger) && TriggerPanelVisible())
					{
						const sf::Vector2f pos = WorldPosition(window, move->position);
						auto& trigger = document.map.triggers[selectedTrigger];
						if (creatingTrigger)
						{
							trigger.x = (std::min)(triggerAnchor.x, pos.x);
							trigger.y = (std::min)(triggerAnchor.y, pos.y);
							trigger.width = (std::max)(1.0f, std::abs(pos.x - triggerAnchor.x));
							trigger.height = (std::max)(1.0f, std::abs(pos.y - triggerAnchor.y));
						}
						else { trigger.x = pos.x - triggerOffset.x; trigger.y = pos.y - triggerOffset.y; }
						document.dirty = true;
					}
					else if (wallDragActive && mode == Mode::Walls)
					{
						if (IsMapArea(position)) PaintWallTo(WorldPosition(window, move->position));
						else lastWallPosition.reset();
					}
					else if (placementDragActive && sf::Mouse::isButtonPressed(sf::Mouse::Button::Left) &&
						mode == Mode::Place && IsMapArea(position) && !IsOverObjectPanel(position))
					{
						PlaceDraggedSprites(WorldPosition(window, move->position));
					}
				}
				else if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>())
				{
					const sf::Vector2f position = EditorPosition(window, wheel->position);
					lastWallPosition.reset();
					if (renameTriggerOpen || renameNpcOpen || healthInputOpen) continue;
					if (pickingTarget)
					{
						if (IsMapArea(position)) zoom = std::clamp(zoom * (wheel->delta > 0 ? 1.2f : 1.0f / 1.2f), 0.25f, 4.0f);
					}
					else if (mapPropertiesOpen && position.x >= 440 && position.x < 820 && position.y >= 330 && position.y < 600)
					{
						const int weatherCount = static_cast<int>(GetWeatherEffectDefinitions().size()) + 1;
						mapWeatherOffset = std::clamp(mapWeatherOffset - (wheel->delta > 0 ? 1 : -1), 0, (std::max)(0, weatherCount - 9));
					}
					else if (mapPropertiesOpen)
					{
						// The map properties dialogue handles scrolling only over its weather list.
					}
					else if (IsOverTriggerPanel(position))
					{
						if (triggerDropdown != TriggerDropdown::None)
						{
							const int maxOffset = (std::max)(0, static_cast<int>(dropdownEntries.size()) - 8);
							dropdownOffset = std::clamp(dropdownOffset - (wheel->delta > 0 ? 3 : -3), 0, maxOffset);
						}
					}
					else if (IsBrowserArea(position))
					{
						const int maxOffset = (std::max)(0, static_cast<int>(browser.visible.size()) - BrowserRows);
						browser.offset = std::clamp(browser.offset - (wheel->delta > 0 ? 3 : -3), 0, maxOffset);
					}
					else if (IsMapArea(position) && !IsOverObjectPanel(position))
						zoom = std::clamp(zoom * (wheel->delta > 0 ? 1.2f : 1.0f / 1.2f), 0.25f, 4.0f);
				}
			}
			const float panDelta = panClock.restart().asSeconds();
			if (window.hasFocus() && !mapPropertiesOpen && !renameTriggerOpen && !renameNpcOpen && !healthInputOpen)
			{
				float panX = static_cast<float>(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) -
					static_cast<float>(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left));
				float panY = static_cast<float>(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down)) -
					static_cast<float>(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up));
				const float panLength = std::sqrt(panX * panX + panY * panY);
				if (panLength > 0.0f)
				{
					const float distance = 500.0f * panDelta / (zoom * panLength);
					camera.x += panX * distance;
					camera.y += panY * distance;
					lastWallPosition.reset();
				}
			}
			if (window.isOpen()) Draw(window, font);
			PollSheetEvents(window);
			PanSheet(panDelta);
			DrawSheetWindow(font);
		}
		sheetWindow.reset();
	}

private:
	MapDocument document;
	std::filesystem::path root;
	HWND owner = nullptr;
	AssetBrowser browser;
	std::size_t selectedObject = static_cast<std::size_t>(-1), selectedTrigger = static_cast<std::size_t>(-1);
	sf::Vector2f camera{ 0.0f, 0.0f }, spawn{ 0.0f, 0.0f }, triggerAnchor{}, triggerOffset{};
	sf::Vector2f resizeStart{}, resizePosition{}, resizeSize{};
	float zoom = 1.0f;
	sf::Vector2f lastMouse{}, lastPlacementPosition{};
	bool placementDragActive = false, hasLastPlacementPosition = false;
	bool wallDragActive = false, wallDragAdds = false;
	std::optional<sf::Vector2f> lastWallPosition;
	bool mapPropertiesOpen = false;
	int mapWeatherOffset = 0;
	bool renameTriggerOpen = false, renameNpcOpen = false, healthInputOpen = false;
	bool editingWalkingArea = false;
	std::string triggerNameInput, healthInput;
	sf::String npcNameInput;
	bool pickingTarget = false;
	MapData targetMap;
	sf::Vector2f sourceCamera{};
	float sourceZoom = 1.0f;
	enum class Mode { Place, Select, Trigger, Walls, Spawn };
	Mode mode = Mode::Place, modeBeforeSpawn = Mode::Place;
	bool panning = false, draggingObject = false, draggingTrigger = false, creatingTrigger = false;
	enum TriggerEdge { Left = 1, Right = 2, Top = 4, Bottom = 8 };
	int resizeEdges = 0;
	MapObjectType newType = MapObjectType::Scenery;
	bool newSolid = false;
	enum class TriggerDropdown { None, Maps, Effects, Weather };
	TriggerDropdown triggerDropdown = TriggerDropdown::None;
	std::vector<std::string> dropdownEntries;
	int dropdownOffset = 0;

	static constexpr float EditorWidth = 1280.0f, EditorHeight = 800.0f;
	static constexpr float MapTop = 88.0f, StatusTop = 770.0f, BrowserWidth = 280.0f;
	static constexpr float MapWidth = EditorWidth - BrowserWidth, MapHeight = StatusTop - MapTop;
	static constexpr int BrowserFirstRow = 122, BrowserRowHeight = 38;
	static constexpr int BrowserRows = (static_cast<int>(StatusTop) - BrowserFirstRow) / BrowserRowHeight;
	static constexpr int PanelOffset = static_cast<int>(MapTop) - 60;
	static constexpr float RibbonButtonTop = 7.0f, RibbonButtonHeight = 35.0f;

	enum class RibbonAction { New, Open, Save, Apply, Properties, ReloadAssets, SelectMode, ObjectType, Sheet };
	struct RibbonButton
	{
		float x, width;
		const char* label;
		const char* help;
		RibbonAction action;
		Mode targetMode = Mode::Place;

		sf::FloatRect Bounds() const { return { { x, RibbonButtonTop }, { width, RibbonButtonHeight } }; }
	};
	static constexpr RibbonButton RibbonButtons[] = {
		{  10,  58, "Neu", "Erstellt eine neue Karte in Assets/Maps.", RibbonAction::New },
		{  73,  68, "Öffnen", "Öffnet eine vorhandene Karte aus Assets/Maps.", RibbonAction::Open },
		{ 146,  80, "Speichern", "Speichert die bearbeitete Karte im Spielordner.", RibbonAction::Save },
		{ 244, 146, "Im Spiel übernehmen", "Aktiviert die gespeicherte Karte im Spiel und setzt die Figur auf den Startpunkt.", RibbonAction::Apply },
		{ 395, 106, "Eigenschaften", "Standardboden und Standardwetter der Karte einstellen.", RibbonAction::Properties },
		{ 519,  70, "Platzieren", "Sprite links wählen; auf der Karte klicken oder ziehen, um Objekte zu platzieren.", RibbonAction::SelectMode, Mode::Place },
		{ 594,  98, "Auswahl (Tab)", "Objekt anklicken oder ziehen. Rechts: Kollision einstellen. Entf: Objekt löschen.", RibbonAction::SelectMode, Mode::Select },
		{ 697,  75, "Trigger (T)", "Auf freier Stelle klicken/ziehen: Zone anlegen. Innen ziehen: bewegen. Rand ziehen: Größe. Rechts: Ereignis beim Betreten festlegen.", RibbonAction::SelectMode, Mode::Trigger },
		{ 777,  76, "Wand (B)", "Viertelfeld anklicken oder ziehen: Wand hinzufügen oder entfernen. Das erste Feld bestimmt den Pinselmodus.", RibbonAction::SelectMode, Mode::Walls },
		{ 858,  75, "Start (P)", "Auf die Karte klicken: Startposition für 'Im Spiel übernehmen' setzen. Esc: zurück zum bisherigen Modus.", RibbonAction::SelectMode, Mode::Spawn },
		{ 951,  83, "Objekttyp", "Ändert den Typ des ausgewählten Objekts oder die Vorgabe für neue Objekte.", RibbonAction::ObjectType },
		{ 1039, 124, "Sheet-Ansicht (G)", "Öffnet das Sprite-Raster; Umschalt + Ziehen wählt mehrere Tiles.", RibbonAction::Sheet },
		{ 1168, 102, "Assets neu", "Liest die Sprite-Dateien und Ordner für den Asset-Browser erneut ein.", RibbonAction::ReloadAssets },
	};

	// Spritesheet view: separate window with content starting at y=70 (window pixels).
	static constexpr float SheetContentY = 70.0f;
	static constexpr int MaxBrushTiles = 4096;
	std::optional<sf::RenderWindow> sheetWindow;
	bool sheetDragging = false, brushTile = false, sheetPanning = false, sheetSelecting = false, sheetDraggingExisting = false;
	int sheetCell = 16;
	float sheetScale = 4.0f, sheetScrollX = 0.0f, sheetScrollY = 0.0f;
	sf::Vector2f lastSheetMouse{};
	sf::IntRect brushRect{}, sheetAnchor{}, sheetSelection{};

	// Resets the sheet view to default scale and scroll position.
	void ResetSheetView()
	{
		sheetScale = 64.0f / static_cast<float>(sheetCell);
		sheetScrollX = sheetScrollY = 0.0f;
	}
	// Clamps the sheet scroll position to stay within valid bounds for the given texture size.
	void ClampSheetScroll(sf::Vector2u size)
	{
		if (!sheetWindow) return;
		const sf::Vector2u view = sheetWindow->getSize();
		sheetScrollX = std::clamp(sheetScrollX, 64.0f - static_cast<float>(view.x), (std::max)(0.0f, size.x * sheetScale - 64.0f));
		sheetScrollY = std::clamp(sheetScrollY, 64.0f + SheetContentY - static_cast<float>(view.y), (std::max)(0.0f, size.y * sheetScale - 64.0f));
	}
	// Clamps the sheet cell size to a valid range and resets the brush tile.
	void SetSheetCell(int value)
	{
		sheetCell = std::clamp(value, 1, 512);
		brushTile = false;
		ResetSheetView();
	}
	// Toggles the sheet window visibility; closes if open, opens if no sprite is selected.
	void ToggleSheet()
	{
		if (sheetWindow)
		{
			sheetWindow.reset();
			sheetDragging = sheetPanning = false;
			return;
		}
		if (browser.selected.empty()) { Error("Bitte zuerst ein Spritesheet auswählen."); return; }
		sheetWindow.emplace(sf::VideoMode({ 900u, 720u }), "MyRPG Sheet-Ansicht", sf::Style::Titlebar | sf::Style::Resize | sf::Style::Close);
		sheetWindow->setFramerateLimit(60);
		sheetWindow->setKeyRepeatEnabled(false);
		ResetSheetView();
	}
	// Returns the tile rectangle under the mouse pointer in window coordinates, or std::nullopt if outside the sheet area.
	std::optional<sf::IntRect> SheetTileAt(sf::Vector2f p)
	{
		if (p.x < 0.0f || p.y < SheetContentY) return std::nullopt;
		sf::Texture* texture = GetCachedTexture(browser.selected);
		if (!texture) return std::nullopt;
		const sf::Vector2u size = texture->getSize();
		const int tx = static_cast<int>(std::floor((p.x + sheetScrollX) / sheetScale));
		const int ty = static_cast<int>(std::floor((p.y - SheetContentY + sheetScrollY) / sheetScale));
		if (tx < 0 || ty < 0 || tx >= static_cast<int>(size.x) || ty >= static_cast<int>(size.y)) return std::nullopt;
		const int cx = tx / sheetCell * sheetCell, cy = ty / sheetCell * sheetCell;
		return sf::IntRect({ cx, cy }, { (std::min)(sheetCell, static_cast<int>(size.x) - cx), (std::min)(sheetCell, static_cast<int>(size.y) - cy) });
	}
	// Calculates the number of tiles in a rectangular selection.
	long long BrushTileCount(const sf::IntRect& rect) const
	{
		return static_cast<long long>((rect.size.x - 1) / sheetCell + 1) * ((rect.size.y - 1) / sheetCell + 1);
	}
	// Returns true if the current brush selection contains multiple tiles.
	bool IsMultiTileBrush() const { return brushTile && BrushTileCount(brushRect) > 1; }
	// Updates the sheet selection rectangle based on the current mouse position.
	void UpdateSheetSelection(sf::Vector2f position)
	{
		if (const auto tile = SheetTileAt(position))
		{
			const int left = (std::min)(sheetAnchor.position.x, tile->position.x);
			const int top = (std::min)(sheetAnchor.position.y, tile->position.y);
			const int right = (std::max)(sheetAnchor.position.x + sheetAnchor.size.x, tile->position.x + tile->size.x);
			const int bottom = (std::max)(sheetAnchor.position.y + sheetAnchor.size.y, tile->position.y + tile->size.y);
			sheetSelection = sf::IntRect({ left, top }, { right - left, bottom - top });
		}
	}

	// Invokes the callback for each selected tile with its texture rectangle and placement offset.
	template<typename F>
	void ForEachBrushTile(F&& action) const
	{
		for (int y = 0; y < brushRect.size.y; y += sheetCell)
			for (int x = 0; x < brushRect.size.x; x += sheetCell)
				action(sf::IntRect({ brushRect.position.x + x, brushRect.position.y + y },
						{ (std::min)(sheetCell, brushRect.size.x - x), (std::min)(sheetCell, brushRect.size.y - y) }),
						sf::Vector2f{ 64.0f * (x / sheetCell), 64.0f * (y / sheetCell) });
	}
	// Handles a click on the spritesheet window: sets cell size, selects a tile, or starts dragging.
	void HandleSheetClick(sf::Vector2f p)
	{
		if (p.y < SheetContentY)
		{
			if (p.y < 6 || p.y >= 34) return;
			if (p.x >= 70 && p.x < 100) SetSheetCell(sheetCell - 1);
			else if (p.x >= 150 && p.x < 180) SetSheetCell(sheetCell + 1);
			else if (p.x >= 195 && p.x < 420)
			{
				const int index = static_cast<int>((p.x - 195) / 45);
				constexpr int presets[] = { 8, 16, 32, 64, 128 };
				if (index >= 0 && index < 5 && std::fmod(p.x - 195, 45.0f) < 40.0f) SetSheetCell(presets[index]);
			}
			return;
		}
		if (const auto tile = SheetTileAt(p))
		{
			SetMode(Mode::Place);
			sheetAnchor = *tile;
			sheetSelecting = sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RShift);
			if (sheetSelecting) sheetSelection = *tile;
			else
			{
				sheetDraggingExisting = IsMultiTileBrush() && brushRect.contains(tile->position);
				if (!sheetDraggingExisting) brushRect = *tile;
				brushTile = true;
			}
			sheetDragging = true;
		}
	}
	// Handles a mouse release on the spritesheet window: places a tile or cancels the drag.
	void HandleSheetRelease(const sf::RenderWindow& window, sf::Vector2i releasePixel)
	{
		if (!sheetDragging) return;
		sheetDragging = false;
		if (sheetSelecting)
		{
			UpdateSheetSelection(sheetWindow->mapPixelToCoords(releasePixel));
			sheetSelecting = false;
			if (BrushTileCount(sheetSelection) > MaxBrushTiles)
				Error("Die Auswahl darf höchstens 4096 Tiles enthalten.");
			else { brushRect = sheetSelection; brushTile = true; }
			return;
		}
		const sf::Vector2u sheetSize = sheetWindow ? sheetWindow->getSize() : sf::Vector2u{};
		if (releasePixel.x >= 0 && releasePixel.y >= 0 && releasePixel.x < static_cast<int>(sheetSize.x) && releasePixel.y < static_cast<int>(sheetSize.y))
		{
			if (sheetDraggingExisting) brushRect = sheetAnchor;
			return;
		}
		const sf::Vector2i pixel = sf::Mouse::getPosition(window);
		const sf::Vector2u size = window.getSize();
		if (pixel.x < 0 || pixel.y < 0 || pixel.x >= static_cast<int>(size.x) || pixel.y >= static_cast<int>(size.y)) return;
		const sf::Vector2f position = EditorPosition(window, pixel);
		if (mapPropertiesOpen || mode != Mode::Place || !IsMapArea(position) || IsOverObjectPanel(position)) return;
		if (document.path.empty()) return;
		hasLastPlacementPosition = false;
		PlaceSelectedSprite(WorldPosition(window, pixel));
		placementDragActive = false;
		hasLastPlacementPosition = false;
	}
	// Polls and handles events for the spritesheet window.
	void PollSheetEvents(const sf::RenderWindow& mainWindow)
	{
		while (sheetWindow && sheetWindow->isOpen())
		{
			const std::optional event = sheetWindow->pollEvent();
			if (!event) break;
			if (event->is<sf::Event::Closed>()) { sheetWindow.reset(); sheetDragging = sheetPanning = false; return; }
			if (const auto* resized = event->getIf<sf::Event::Resized>())
				sheetWindow->setView(sf::View(sf::FloatRect({ 0.0f, 0.0f }, { static_cast<float>(resized->size.x), static_cast<float>(resized->size.y) })));
			else if (const auto* key = event->getIf<sf::Event::KeyPressed>())
			{
				if (key->code == sf::Keyboard::Key::Escape || key->code == sf::Keyboard::Key::G) { ToggleSheet(); return; }
			}
			else if (const auto* press = event->getIf<sf::Event::MouseButtonPressed>())
			{
				const sf::Vector2f position = sheetWindow->mapPixelToCoords(press->position);
				if (press->button == sf::Mouse::Button::Left) HandleSheetClick(position);
				else if (press->button == sf::Mouse::Button::Middle && position.y >= SheetContentY) { sheetPanning = true; lastSheetMouse = position; }
			}
			else if (const auto* release = event->getIf<sf::Event::MouseButtonReleased>())
			{
				if (release->button == sf::Mouse::Button::Left) HandleSheetRelease(mainWindow, release->position);
				else if (release->button == sf::Mouse::Button::Middle) sheetPanning = false;
			}
			else if (const auto* move = event->getIf<sf::Event::MouseMoved>())
			{
				const sf::Vector2f position = sheetWindow->mapPixelToCoords(move->position);
				if (sheetPanning)
				{
					sheetScrollX -= position.x - lastSheetMouse.x;
					sheetScrollY -= position.y - lastSheetMouse.y;
					lastSheetMouse = position;
				}
				else if (sheetDragging && sheetSelecting) UpdateSheetSelection(position);
			}
			else if (const auto* wheel = event->getIf<sf::Event::MouseWheelScrolled>())
			{
				const sf::Vector2f position = sheetWindow->mapPixelToCoords(wheel->position);
				if (position.y < SheetContentY) continue;
				// Zoom around the mouse pointer so the point under the pointer stays fixed.
				const float oldScale = sheetScale;
				sheetScale = std::clamp(sheetScale * (wheel->delta > 0 ? 1.2f : 1.0f / 1.2f), 0.25f, 32.0f);
				const float ratio = sheetScale / oldScale;
				sheetScrollX = (position.x + sheetScrollX) * ratio - position.x;
				sheetScrollY = (position.y - SheetContentY + sheetScrollY) * ratio - (position.y - SheetContentY);
			}
		}
	}
	void PanSheet(float delta)
	{
		if (!sheetWindow || !sheetWindow->hasFocus()) return;
		const float panX = static_cast<float>(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) -
			static_cast<float>(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left));
		const float panY = static_cast<float>(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down)) -
			static_cast<float>(sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up));
		const float length = std::sqrt(panX * panX + panY * panY);
		if (length <= 0.0f) return;
		sheetScrollX += panX * 500.0f * delta / length;
		sheetScrollY += panY * 500.0f * delta / length;
	}
	// Draws the spritesheet window with the selected texture, grid lines, and brush selection.
	void DrawSheetWindow(const sf::Font& font)
	{
		if (!sheetWindow) return;
		sf::RenderWindow& window = *sheetWindow;
		window.clear(sf::Color(30, 33, 40));
		sf::Texture* texture = GetCachedTexture(browser.selected);
		if (texture)
		{
			const sf::Vector2u size = texture->getSize();
			ClampSheetScroll(size);
			const sf::Vector2f origin{ -sheetScrollX, SheetContentY - sheetScrollY };
			sf::RectangleShape backdrop({ size.x * sheetScale, size.y * sheetScale });
			backdrop.setPosition(origin);
			backdrop.setFillColor(sf::Color(55, 58, 66));
			window.draw(backdrop);
			sf::Sprite sprite(*texture);
			sprite.setPosition(origin);
			sprite.setScale({ sheetScale, sheetScale });
			window.draw(sprite);
			sf::VertexArray lines(sf::PrimitiveType::Lines);
			const sf::Color lineColor(255, 255, 255, 70);
			const float step = sheetCell * sheetScale, width = size.x * sheetScale, height = size.y * sheetScale;
			for (float x = 0; x <= width + 0.5f; x += step) { lines.append(sf::Vertex({ origin.x + x, origin.y }, lineColor)); lines.append(sf::Vertex({ origin.x + x, origin.y + height }, lineColor)); }
			for (float y = 0; y <= height + 0.5f; y += step) { lines.append(sf::Vertex({ origin.x, origin.y + y }, lineColor)); lines.append(sf::Vertex({ origin.x + width, origin.y + y }, lineColor)); }
			window.draw(lines);
			auto outline = [&](const sf::IntRect& rect, sf::Color color)
			{
				sf::RectangleShape box({ rect.size.x * sheetScale, rect.size.y * sheetScale });
				box.setPosition({ origin.x + rect.position.x * sheetScale, origin.y + rect.position.y * sheetScale });
				box.setFillColor(sf::Color(color.r, color.g, color.b, 40));
				box.setOutlineColor(color);
				box.setOutlineThickness(2.0f);
				window.draw(box);
			};
			if (brushTile) outline(brushRect, sf::Color::Yellow);
			if (sheetDragging && sheetSelecting) outline(sheetSelection, sf::Color::Cyan);
			else if (const auto hover = SheetTileAt(window.mapPixelToCoords(sf::Mouse::getPosition(window)))) outline(*hover, sf::Color::Cyan);
		}
		sf::RectangleShape bar({ static_cast<float>(window.getSize().x), SheetContentY });
		bar.setFillColor(sf::Color(35, 38, 45));
		window.draw(bar);
		auto button = [&](float x, float w, const std::string& text, bool active = false)
		{
			sf::RectangleShape shape({ w, 28 });
			shape.setPosition({ x, 6 });
			shape.setFillColor(active ? sf::Color(70, 105, 110) : sf::Color(65, 70, 80));
			window.draw(shape);
			Label(window, font, text, x + 6, 10, 14);
		};
		Label(window, font, "Raster:", 8, 10, 14);
		button(70, 30, "-");
		Label(window, font, std::to_string(sheetCell), 110, 10, 14);
		button(150, 30, "+");
		constexpr int presets[] = { 8, 16, 32, 64, 128 };
		for (int i = 0; i < 5; ++i) button(195.0f + 45.0f * i, 40, std::to_string(presets[i]), presets[i] == sheetCell);
		char info[96];
		std::snprintf(info, sizeof info, "Zelle %d px -> 64 px im Spiel | Ansicht x%.2f", sheetCell, sheetScale);
		Label(window, font, info, 8, 40, 12);
		Label(window, font, "Klick: Tile | Umschalt + Ziehen: Bereich | Auswahl auf Karte ziehen | WASD/Pfeile/Mitteltaste: bewegen | Rad: Zoom", 8, 54, 11);
		window.display();
	}

	bool TriggerPanelVisible() const
	{
		return mode == Mode::Trigger && selectedTrigger < document.map.triggers.size();
	}

	// Reports whether the object panel has a valid object or placement mode to display.
	bool ObjectPanelVisible() const
	{
		return mode == Mode::Place || (mode == Mode::Select && selectedObject < document.map.objects.size());
	}
	// Returns the screen rectangle for the map properties panel.
	static sf::FloatRect PropertiesBounds(float height)
	{
		return { { 960.0f, 70.0f + PanelOffset }, { 320.0f, height } };
	}
	// Checks if the given position is over the trigger panel.
	bool IsOverTriggerPanel(sf::Vector2f position) const
	{
		return TriggerPanelVisible() && PropertiesBounds(590.0f).contains(position);
	}
	// Returns the height of the object panel based on the selected object type.
	float ObjectPanelHeight() const
	{
		return mode == Mode::Select && selectedObject < document.map.objects.size() &&
			document.map.objects[selectedObject].type == MapObjectType::Npc ? 540.0f : 200.0f;
	}
	// Checks if the given position is over the object panel.
	bool IsOverObjectPanel(sf::Vector2f position) const
	{
		return ObjectPanelVisible() && PropertiesBounds(ObjectPanelHeight()).contains(position);
	}
	// Determines which edges of a trigger zone the mouse cursor is hovering over.
	int TriggerEdgesAt(const TriggerZone& trigger, sf::Vector2f pos) const
	{
		const float tolerance = 6.0f / zoom;
		const float left = std::abs(pos.x - trigger.x), right = std::abs(pos.x - (trigger.x + trigger.width));
		const float top = std::abs(pos.y - trigger.y), bottom = std::abs(pos.y - (trigger.y + trigger.height));
		int edges = 0;
		if (pos.y >= trigger.y - tolerance && pos.y <= trigger.y + trigger.height + tolerance)
		{
			if (left <= tolerance && left <= right) edges |= Left;
			else if (right <= tolerance) edges |= Right;
		}
		if (pos.x >= trigger.x - tolerance && pos.x <= trigger.x + trigger.width + tolerance)
		{
			if (top <= tolerance && top <= bottom) edges |= Top;
			else if (bottom <= tolerance) edges |= Bottom;
		}
		return edges;
	}

	// Resizes the selected trigger from its captured edges while keeping dimensions positive.
	void ResizeTrigger(sf::Vector2f pos)
	{
		auto& trigger = document.map.triggers[selectedTrigger];
		const sf::Vector2f delta = pos - resizeStart;
		float left = resizePosition.x, top = resizePosition.y;
		float right = left + resizeSize.x, bottom = top + resizeSize.y;
		if (resizeEdges & Left) left = (std::min)(left + delta.x, right - 1.0f);
		if (resizeEdges & Right) right = (std::max)(right + delta.x, left + 1.0f);
		if (resizeEdges & Top) top = (std::min)(top + delta.y, bottom - 1.0f);
		if (resizeEdges & Bottom) bottom = (std::max)(bottom + delta.y, top + 1.0f);
		const float width = right - left, height = bottom - top;
		if (trigger.x != left || trigger.y != top || trigger.width != width || trigger.height != height)
		{
			trigger.x = left; trigger.y = top; trigger.width = width; trigger.height = height;
			document.dirty = true;
		}
	}

	void Error(const std::string& message) const
	{
		std::fprintf(stderr, "Map-Editor: %s\n", message.c_str());
		const std::wstring wideMessage = sf::String::fromUtf8(message.begin(), message.end()).toWideString();
		MessageBoxW(owner, wideMessage.c_str(), L"Map-Editor", MB_OK | MB_ICONERROR);
	}
	bool ConfirmDiscard() const
	{
		return !document.dirty || MessageBoxW(owner, L"Ungespeicherte Änderungen verwerfen?", L"Map-Editor", MB_YESNO | MB_ICONWARNING) == IDYES;
	}
	bool ConfirmEditorClose() const
	{
		return document.dirty ? ConfirmDiscard() :
			MessageBoxW(owner, L"Map-Editor wirklich schließen?", L"Map-Editor", MB_YESNO | MB_ICONQUESTION) == IDYES;
	}
	static bool SafeName(const std::string& value)
	{
		return !value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) {
			return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
		});
	}
	void RefreshAssets()
	{
		std::string error;
		if (!browser.Refresh(root, error)) Error(error);
	}
	// Opens a dropdown menu with map, effect, or weather options for the selected trigger.
	void OpenTriggerDropdown(TriggerDropdown type)
	{
		if (!TriggerPanelVisible()) { Error("Bitte zuerst eine Triggerzone auswählen."); return; }
		if (triggerDropdown == type) { triggerDropdown = TriggerDropdown::None; return; }
		std::vector<std::string> entries;
		if (type == TriggerDropdown::Maps)
		{
			std::error_code ec;
			const auto directory = root / L"Assets" / L"Maps";
			std::filesystem::directory_iterator it(directory, ec), end;
			if (ec) { Error("Kartenverzeichnis konnte nicht gelesen werden: " + ec.message()); return; }
			while (it != end)
			{
				const auto path = it->path();
				const bool regular = it->is_regular_file(ec);
				if (ec) { Error("Kartendatei konnte nicht geprüft werden: " + ec.message()); return; }
				if (regular && path.extension() == L".map")
				{
					const std::string name = path.stem().string();
					if (!name.empty() && name.find_first_of(" \t\r\n\\/:*?\"<>|") == std::string::npos)
						entries.push_back("Load_" + name);
					else std::fprintf(stderr, "Map-Editor: Nicht unterstützter Kartenname: %s\n", name.c_str());
				}
				it.increment(ec);
				if (ec) { Error("Kartenverzeichnis konnte nicht vollständig gelesen werden: " + ec.message()); return; }
			}
			std::sort(entries.begin(), entries.end());
		}
		else if (type == TriggerDropdown::Effects)
		{
			entries = { "screen_shake" };
			for (const auto& effect : GetMagicEffectDefinitions()) entries.push_back("magic_" + effect.id);
		}
		else
		{
			entries = { "weather_none" };
			for (const auto& effect : GetWeatherEffectDefinitions()) entries.push_back("weather_" + effect.id);
		}
		entries.insert(entries.begin(), NoTriggerEvent);
		dropdownEntries = std::move(entries);
		dropdownOffset = 0;
		triggerDropdown = type;
	}
	void ToggleTriggerGlow()
	{
		if (!TriggerPanelVisible()) { Error("Bitte zuerst eine Triggerzone auswählen."); return; }
		auto& trigger = document.map.triggers[selectedTrigger];
		trigger.glow = !trigger.glow;
		document.dirty = true;
	}
	// Loads the target map for a trigger event by resolving the event name to a map path.
	void BeginTargetPick()
	{
		const auto& trigger = document.map.triggers[selectedTrigger];
		std::string relativePath;
		if (!TryResolveMapTransitionTarget(trigger.eventName, relativePath))
		{
			Error("Ungültige Zielkarte für diesen Trigger.");
			return;
		}
		const std::filesystem::path targetPath = (root / relativePath).lexically_normal();
		MapData loaded;
		if (targetPath == document.path.lexically_normal()) loaded = document.map;
		else if (!TryLoadMapFromFile(targetPath.string(), loaded))
		{
			Error("Die Zielkarte konnte nicht geladen werden: " + targetPath.string());
			return;
		}
		targetMap = std::move(loaded);
		sourceCamera = camera;
		sourceZoom = zoom;
		camera = { trigger.spawnX, trigger.spawnY };
		pickingTarget = true;
		panning = draggingObject = draggingTrigger = creatingTrigger = false;
		resizeEdges = 0;
		placementDragActive = hasLastPlacementPosition = false;
		sheetWindow.reset();
		sheetDragging = sheetPanning = false;
	}
	// Cancels the target map selection and restores the original camera position.
	void EndTargetPick()
	{
		pickingTarget = false;
		panning = false;
		camera = sourceCamera;
		zoom = sourceZoom;
		targetMap = MapData{};
	}
	// Confirms and applies the new trigger name to the document.
	void ConfirmTriggerName()
	{
		std::string error;
		if (!document.RenameTrigger(selectedTrigger, triggerNameInput, error)) { Error(error); return; }
		renameTriggerOpen = false;
		if (document.map.triggers[selectedTrigger].eventName == DialogueTriggerEvent) EditTriggerDialogue(true);
	}
	// Opens or edits the dialogue file for a trigger's monologue event.
	void EditTriggerDialogue(bool askBeforeEditing)
	{
		const auto& trigger = document.map.triggers[selectedTrigger];
		EditDialogueFile(trigger.id, "monologue", { "Standardtext, wenn man keinen festlegt.", "Hier ist sowieso noch alles recht unfertig." }, askBeforeEditing);
	}
	// Opens or edits the dialogue file for an NPC's greeting message.
	void EditNpcDialogue()
	{
		if (selectedObject >= document.map.objects.size() || document.map.objects[selectedObject].type != MapObjectType::Npc)
		{
			Error("Bitte zuerst einen NPC auswählen.");
			return;
		}
		const auto& npc = document.map.objects[selectedObject];
		if (npc.npcName.empty())
		{
			Error("Bitte zuerst einen Anzeigenamen für den NPC festlegen.");
			return;
		}
		EditDialogueFile(npc.npcName, "greeting", { "Hallo, Reisender!", "Was kann ich für dich tun?" }, false);
	}
	// Creates or edits a dialogue file for a named entity (NPC or trigger).
	void EditDialogueFile(const std::string& name, const std::string& section,
		const std::vector<std::string>& defaultParagraphs, bool askBeforeEditing)
	{
		std::filesystem::path relativePath;
		std::string error;
		if (!ResolveDialoguePath(name, relativePath, error)) { Error(error); return; }
		const auto path = root / relativePath;
		std::error_code ec;
		const bool exists = std::filesystem::exists(path, ec);
		if (ec) { Error("Dialoguedatei konnte nicht geprüft werden: " + ec.message()); return; }
		if (exists)
		{
			const bool regular = std::filesystem::is_regular_file(path, ec);
			if (ec) { Error("Dialoguedatei konnte nicht geprüft werden: " + ec.message()); return; }
			if (!regular) { Error("Der Dialoguepfad bezeichnet keine reguläre Datei."); return; }
		}
		if (!exists || askBeforeEditing)
		{
			const std::wstring question = path.filename().wstring() + (exists ?
				L" bereits vorhanden. Dialoguedatei bearbeiten?" : L" erstellen und bearbeiten?");
			const int choice = MessageBoxW(owner, question.c_str(), L"Map-Editor - Dialogue", MB_YESNO | MB_ICONQUESTION);
			if (choice == 0) { Error("Die Dialogueabfrage konnte nicht angezeigt werden."); return; }
			if (choice != IDYES) return;
		}
		if (!exists)
		{
			std::filesystem::create_directories(path.parent_path(), ec);
			if (ec) { Error("Dialogueverzeichnis konnte nicht erstellt werden: " + ec.message()); return; }
			const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (file == INVALID_HANDLE_VALUE)
			{
				Error("Dialoguedatei konnte nicht erstellt werden (Windows-Fehler " + std::to_string(GetLastError()) + ").");
				return;
			}
			const std::string contents = nlohmann::json{ { section, defaultParagraphs } }.dump(2) + "\n";
			DWORD written = 0;
			const bool writeSucceeded = WriteFile(file, contents.data(), static_cast<DWORD>(contents.size()), &written, nullptr) != 0;
			const DWORD writeError = writeSucceeded ? ERROR_WRITE_FAULT : GetLastError();
			const bool saved = writeSucceeded && written == contents.size();
			const bool closed = CloseHandle(file) != 0;
			const DWORD closeError = closed ? ERROR_SUCCESS : GetLastError();
			if (!saved || !closed)
			{
				Error("Dialoguedatei konnte nicht gespeichert werden (Windows-Fehler " + std::to_string(saved ? closeError : writeError) + ").");
				if (!DeleteFileW(path.c_str())) Error("Die unvollständige Dialoguedatei konnte nicht entfernt werden (Windows-Fehler " + std::to_string(GetLastError()) + ").");
				return;
			}
		}
		const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(owner, L"open", path.c_str(), nullptr, root.c_str(), SW_SHOWNORMAL));
		if (result <= 32) Error("Windows konnte die Dialoguedatei nicht öffnen. Bitte eine Standard-App für .json festlegen (Shell-Fehler " + std::to_string(result) + ").");
	}
	void ConfirmNpcName()
	{
		// Confirms and applies new NPC name if a valid NPC is selected
		if (selectedObject >= document.map.objects.size() || document.map.objects[selectedObject].type != MapObjectType::Npc)
		{
			Error("Bitte zuerst einen NPC auswählen.");
			return;
		}
		const auto utf8 = npcNameInput.toUtf8();
		const std::string name(utf8.begin(), utf8.end());
		auto& object = document.map.objects[selectedObject];
		if (object.npcName != name) { object.npcName = name; document.dirty = true; }
		renameNpcOpen = false;
	}
	void ConfirmNpcHealth()
	{
		if (selectedObject >= document.map.objects.size() || document.map.objects[selectedObject].type != MapObjectType::Npc)
		{
			Error("Bitte zuerst einen NPC auswählen.");
			return;
		}
		std::optional<int> value;
		if (!healthInput.empty())
		{
			int parsed = 0;
			const auto result = std::from_chars(healthInput.data(), healthInput.data() + healthInput.size(), parsed);
			if (result.ec != std::errc{} || result.ptr != healthInput.data() + healthInput.size() || parsed <= 0)
			{
				Error("HP muss eine positive ganze Zahl sein, oder leer für den Standardwert.");
				return;
			}
			value = parsed;
		}
		auto& object = document.map.objects[selectedObject];
		if (object.healthOverride != value)
		{
			object.healthOverride = value;
			object.health = value.value_or(DefaultNpcHealth(object));
			document.dirty = true;
		}
		healthInputOpen = false;
	}
	void HandleTriggerPanelClick(int x, int y)
	{
		// Handles clicks on the trigger panel area, ignoring clicks outside the trigger name input button
		if (x < 970 || x >= 1270) return;
		if (x >= 1165 && y >= 75 && y < 100)
		{
			triggerNameInput = document.map.triggers[selectedTrigger].id;
			renameTriggerOpen = true;
			triggerDropdown = TriggerDropdown::None;
			panning = draggingObject = draggingTrigger = creatingTrigger = false;
			resizeEdges = 0;
			sheetWindow.reset();
			sheetDragging = sheetPanning = false;
		}
		else if (y >= 150 && y < 180) OpenTriggerDropdown(TriggerDropdown::Maps);
		else if (y >= 205 && y < 235) OpenTriggerDropdown(TriggerDropdown::Effects);
		else if (y >= 260 && y < 290) OpenTriggerDropdown(TriggerDropdown::Weather);
		else if (triggerDropdown == TriggerDropdown::None && y >= 340 && y < 374 && document.map.triggers[selectedTrigger].eventName.starts_with("Load_")) BeginTargetPick();
		else if (triggerDropdown == TriggerDropdown::None && y >= 400 && y < 434)
		{
			auto& eventName = document.map.triggers[selectedTrigger].eventName;
			if (eventName != DialogueTriggerEvent) { eventName = DialogueTriggerEvent; document.dirty = true; }
			EditTriggerDialogue(true);
		}
		else if (triggerDropdown == TriggerDropdown::None && y >= 450 && y < 484 && document.map.triggers[selectedTrigger].eventName == DialogueTriggerEvent) EditTriggerDialogue(false);
		else if (y >= 530 && y < 555) ToggleTriggerGlow();
		else if (triggerDropdown != TriggerDropdown::None && y >= 300 && y < 492)
		{
			const std::size_t index = static_cast<std::size_t>(dropdownOffset + (y - 300) / 24);
			if (index < dropdownEntries.size())
			{
				auto& eventName = document.map.triggers[selectedTrigger].eventName;
				if (eventName != dropdownEntries[index]) { eventName = dropdownEntries[index]; document.dirty = true; }
				triggerDropdown = TriggerDropdown::None;
			}
		}
	}
	bool ChoosePath(bool create, std::filesystem::path& result)
	{
		// Opens a file dialog to select or create a map file in the Assets/Maps directory
		const std::filesystem::path maps = root / L"Assets" / L"Maps";
		std::vector<wchar_t> file(32768, L'\0');
		const std::wstring initial = maps.wstring();
		OPENFILENAMEW dialogue{};
		dialogue.lStructSize = sizeof(dialogue);
		dialogue.hwndOwner = owner;
		dialogue.lpstrFilter = L"Map-Dateien (*.map)\0*.map\0\0";
		dialogue.lpstrFile = file.data();
		dialogue.nMaxFile = static_cast<DWORD>(file.size());
		dialogue.lpstrInitialDir = initial.c_str();
		dialogue.lpstrDefExt = L"map";
		dialogue.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (create ? 0 : OFN_FILEMUSTEXIST);
		if (!(create ? GetSaveFileNameW(&dialogue) : GetOpenFileNameW(&dialogue)))
		{
			const DWORD code = CommDlgExtendedError();
			if (code != 0) Error("Dateidialogue fehlgeschlagen: " + std::to_string(code));
			return false;
		}
		result = file.data();
		std::error_code ec;
		const bool isInMaps = std::filesystem::equivalent(result.parent_path(), maps, ec);
		if (ec) { Error("Kartenpfad konnte nicht geprüft werden: " + ec.message()); return false; }
		if (!isInMaps || result.extension() != L".map")
		{
			Error("Karten müssen direkt in Assets/Maps liegen und die Endung .map haben.");
			return false;
		}
		if (create && !SafeName(result.stem().string()))
		{
			Error("Neue Karten müssen einen Namen aus Buchstaben, Ziffern, _ oder - haben.");
			return false;
		}
		if (create && std::filesystem::exists(result, ec))
		{
			Error("Diese Karte existiert bereits. Bitte öffnen oder einen anderen Namen wählen.");
			return false;
		}
		if (ec) { Error("Kartenpfad konnte nicht geprüft werden: " + ec.message()); return false; }
		return true;
	}
	void Open(bool create)
	{
		// Opens or creates a new map, discarding unsaved changes if necessary
		if (!ConfirmDiscard()) return;
		std::filesystem::path path;
		if (!ChoosePath(create, path)) return;
		if (create)
		{
			document.New(path, path.stem().string());
			spawn = { 0.0f, 0.0f };
		}
		else
		{
			std::string error;
			if (!document.Load(path, error)) { Error(error); return; }
			spawn = { 0.0f, 0.0f };
		}
		camera = spawn;
		selectedObject = static_cast<std::size_t>(-1);
		selectedTrigger = static_cast<std::size_t>(-1);
		triggerDropdown = TriggerDropdown::None;
		draggingTrigger = creatingTrigger = false;
		resizeEdges = 0;
	}
	bool Save()
	{
		// Saves the current map and resets selection state
		std::string error;
		if (!document.Save(error)) { Error(error); return false; }
		selectedObject = static_cast<std::size_t>(-1);
		selectedTrigger = static_cast<std::size_t>(-1);
		triggerDropdown = TriggerDropdown::None;
		draggingTrigger = creatingTrigger = false;
		resizeEdges = 0;
		return true;
	}
	void Apply(GameState& game)
	{
		// Applies the edited map to the game state, with validation and optional save
		if (document.dirty)
		{
			if (MessageBoxW(owner, L"Die Karte muss vor der Übernahme gespeichert werden. Jetzt speichern?", L"Map-Editor", MB_YESNO | MB_ICONQUESTION) != IDYES || !Save()) return;
		}
		if (document.path.empty()) { Error("Bitte zuerst eine Karte oeffnen oder erstellen."); return; }
		std::string error;
		if (!document.IsCurrent(error)) { Error(error); return; }
		MapData loaded = document.map;
		GameState test;
		test.activeMap = loaded;
		bool warning = IsSolidObjectBlockingPosition(test, spawn.x, spawn.y);
		for (const TriggerZone& trigger : loaded.triggers) warning = warning || (trigger.eventName != NoTriggerEvent && IsPlayerOverlappingTrigger(trigger, spawn.x, spawn.y));
		if (warning && MessageBoxW(owner, L"Die Spielerposition liegt in einem Hindernis oder Trigger. Trotzdem übernehmen?", L"Map-Editor", MB_YESNO | MB_ICONWARNING) != IDYES) return;
		game.activeMap = std::move(loaded);
		game.activeMapPath = document.path.lexically_relative(root).generic_string();
		game.player.x = spawn.x;
		game.player.y = spawn.y;
		game.player.moving = false;
		game.weather = WeatherState{ game.activeMap.defaultWeather };
		game.cameraShake = CameraShakeState{};
		game.mapTransition = MapTransitionState{};
		ClearMagicEffects(game.magicEffects);
		game.lastTriggeredEvent = "MapLoaded: " + game.activeMap.id;
		MessageBoxW(owner, L"Die Karte ist jetzt im Spiel aktiv. Das Spiel bleibt bis zum Schließen des Editors pausiert.", L"Map-Editor", MB_OK | MB_ICONINFORMATION);
	}
	static sf::FloatRect EditorViewport(sf::Vector2u windowSize)
	{
		// Calculates the editor viewport rectangle maintaining aspect ratio
		if (windowSize.x == 0u || windowSize.y == 0u) return { { 0.0f, 0.0f }, { 1.0f, 1.0f } };
		const float windowRatio = static_cast<float>(windowSize.x) / static_cast<float>(windowSize.y);
		constexpr float editorRatio = EditorWidth / EditorHeight;
		if (windowRatio > editorRatio)
		{
			const float width = editorRatio / windowRatio;
			return { { (1.0f - width) * 0.5f, 0.0f }, { width, 1.0f } };
		}
		if (windowRatio < editorRatio)
		{
			const float height = windowRatio / editorRatio;
			return { { 0.0f, (1.0f - height) * 0.5f }, { 1.0f, height } };
		}
		return { { 0.0f, 0.0f }, { 1.0f, 1.0f } };
	}
	sf::View EditorView(const sf::RenderWindow& window) const
	{
		// Creates an SFML view for the editor area with proper viewport mapping
		sf::View view(sf::FloatRect({ 0.0f, 0.0f }, { EditorWidth, EditorHeight }));
		view.setViewport(EditorViewport(window.getSize()));
		return view;
	}
	sf::View MapView(const sf::RenderWindow& window) const
	{
		// Creates an SFML view for the map area with zoom and camera offset
		const sf::FloatRect editorViewport = EditorViewport(window.getSize());
		sf::View view(sf::FloatRect({ 0.0f, 0.0f }, { MapWidth / zoom, MapHeight / zoom }));
		view.setViewport({
			{ editorViewport.position.x + (BrowserWidth / EditorWidth) * editorViewport.size.x,
			  editorViewport.position.y + (MapTop / EditorHeight) * editorViewport.size.y },
			{ (MapWidth / EditorWidth) * editorViewport.size.x,
			  (MapHeight / EditorHeight) * editorViewport.size.y }
		});
		return view;
	}
	sf::Vector2f EditorPosition(const sf::RenderWindow& window, sf::Vector2i pixel) const
	{
		// Converts screen pixel coordinates to editor world coordinates
		return window.mapPixelToCoords(pixel, EditorView(window));
	}
	static bool IsMapArea(sf::Vector2f position)
	{
		// Checks if a position is within the map drawing area
		return sf::FloatRect({ BrowserWidth, MapTop }, { MapWidth, MapHeight }).contains(position);
	}
	static bool IsBrowserArea(sf::Vector2f position)
	{
		// Checks if a position is within the asset browser area
		return sf::FloatRect({ 0.0f, MapTop }, { BrowserWidth, MapHeight }).contains(position);
	}
	bool PlaceSelectedSprite(sf::Vector2f position)
	{
		// Places the selected asset or brush at a map position, snapping ground and scenery to the grid.
		if (document.path.empty() || browser.selected.empty()) return false;
		if (newType == MapObjectType::Scenery || newType == MapObjectType::Ground)
		{
			position.x = SnapToGrid(position.x, 64.0f);
			position.y = SnapToGrid(position.y, 64.0f);
		}
		if (hasLastPlacementPosition && position == lastPlacementPosition) return false;
		std::size_t number = 1;
		auto place = [&](sf::Vector2f offset, const sf::IntRect* tile)
		{
			std::string id;
			do { id = "object_" + std::to_string(number++); } while (document.HasUsedId(id));
			MapObject object{ id, newType, position.x + offset.x, position.y + offset.y, browser.selected, newSolid };
			ApplyNpcAssetDefaults(object);
			if (object.type == MapObjectType::Npc) object.health = DefaultNpcHealth(object);
			if (tile)
			{
				object.hasTile = true;
				object.tileX = tile->position.x; object.tileY = tile->position.y;
				object.tileWidth = tile->size.x; object.tileHeight = tile->size.y;
			}
			document.map.objects.push_back(std::move(object));
		};
		if (brushTile) ForEachBrushTile([&](const sf::IntRect& tile, sf::Vector2f offset) { place(offset, &tile); });
		else place({}, nullptr);
		document.dirty = true;
		lastPlacementPosition = position;
		hasLastPlacementPosition = true;
		placementDragActive = true;
		return true;
	}
	void PlaceDraggedSprites(sf::Vector2f position)
	{
		// Repeats a single-tile brush along the drag path; multi-tile brushes are placed as one stamp.
		if (IsMultiTileBrush()) return;
		if (!hasLastPlacementPosition)
		{
			PlaceSelectedSprite(position);
			return;
		}
		const sf::Vector2f start = lastPlacementPosition;
		const sf::Vector2f delta = position - start;
		const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);
		constexpr float spacing = 64.0f;
		const int count = static_cast<int>(distance / spacing);
		for (int index = 1; index <= count; ++index)
		{
			const float fraction = spacing * static_cast<float>(index) / distance;
			PlaceSelectedSprite(start + delta * fraction);
		}
	}
	sf::Vector2f WorldPosition(const sf::RenderWindow& window, sf::Vector2i pixel) const
	{
		// Converts screen pixel coordinates to world coordinates accounting for camera offset
		const sf::Vector2f pos = window.mapPixelToCoords(pixel, MapView(window));
		const int width = static_cast<int>(MapWidth / zoom), height = static_cast<int>(MapHeight / zoom);
		return { pos.x + camera.x - width * 0.5f, pos.y + camera.y - height * 0.5f };
	}
	static std::optional<WalkingCell> WallCellAt(sf::Vector2f position)
	{
		const float x = std::floor(position.x / WallCellSize), y = std::floor(position.y / WallCellSize);
		if (!std::isfinite(x) || !std::isfinite(y) || x < WallCellMinIndex || x > WallCellMaxIndex ||
			y < WallCellMinIndex || y > WallCellMaxIndex) return std::nullopt;
		return WalkingCell{ static_cast<int>(x), static_cast<int>(y) };
	}
	void PaintWallTo(sf::Vector2f position)
	{
		const auto end = WallCellAt(position);
		if (!end)
		{
			wallDragActive = false;
			lastWallPosition.reset();
			Error("Diese Rasterposition liegt außerhalb des unterstützten Bereichs.");
			return;
		}
		const sf::Vector2f start = lastWallPosition.value_or(position);
		WalkingCell cell = *WallCellAt(start);
		const double dx = static_cast<double>(position.x) - start.x, dy = static_cast<double>(position.y) - start.y;
		const int stepX = (dx > 0.0) - (dx < 0.0), stepY = (dy > 0.0) - (dy < 0.0);
		auto crossing = [](double origin, double delta, int index, int step)
		{
			if (step == 0) return 2.0;
			const double boundary = static_cast<double>(index + (step > 0 ? 1 : 0)) * WallCellSize;
			return (boundary - origin) / delta;
		};
		auto& cells = document.map.wallCells;
		while (true)
		{
			const auto found = std::find(cells.begin(), cells.end(), cell);
			if (wallDragAdds && found == cells.end())
			{
				if (cells.size() >= MaxWallCells)
				{
					wallDragActive = false;
					lastWallPosition.reset();
					Error("Eine Karte darf höchstens 16384 Wand-Viertelfelder enthalten.");
					return;
				}
				cells.push_back(cell);
				document.dirty = true;
			}
			else if (!wallDragAdds && found != cells.end())
			{
				cells.erase(found);
				document.dirty = true;
			}
			if (cell == *end) break;
			const double nextX = cell.x == end->x ? 2.0 : crossing(start.x, dx, cell.x, stepX);
			const double nextY = cell.y == end->y ? 2.0 : crossing(start.y, dy, cell.y, stepY);
			if (nextX <= nextY) cell.x += stepX;
			if (nextY <= nextX) cell.y += stepY;
		}
		lastWallPosition = position;
	}
	void SetMode(Mode next)
	{
		// Sets the current editor mode and cleans up previous mode state
		editingWalkingArea = false;
		wallDragActive = false;
		lastWallPosition.reset();
		if (mode == next) return;
		if (next == Mode::Spawn) modeBeforeSpawn = mode;
		else
		{
			selectedObject = selectedTrigger = static_cast<std::size_t>(-1);
		}
		mode = next;
		triggerDropdown = TriggerDropdown::None;
		panning = draggingObject = draggingTrigger = creatingTrigger = false;
		placementDragActive = hasLastPlacementPosition = sheetDragging = false;
		resizeEdges = 0;
	}
	void ToggleMode(Mode next)
	{
		// Toggles between the current mode and the next mode
		const Mode editingMode = mode == Mode::Spawn ? modeBeforeSpawn : mode;
		SetMode(editingMode == next ? Mode::Place : next);
	}
	void HandleKey(sf::Keyboard::Key key, sf::RenderWindow& window)
	{
		// Handles keyboard input for editor controls, dialogues, and mode toggling
		if (renameTriggerOpen || renameNpcOpen || healthInputOpen)
		{
			if (key == sf::Keyboard::Key::Escape) { renameTriggerOpen = false; renameNpcOpen = false; healthInputOpen = false; }
			else if (key == sf::Keyboard::Key::Enter) { if (renameTriggerOpen) ConfirmTriggerName(); else if (renameNpcOpen) ConfirmNpcName(); else ConfirmNpcHealth(); }
			return;
		}
		if (pickingTarget)
		{
			if (key == sf::Keyboard::Key::Escape) EndTargetPick();
			return;
		}
		if (mapPropertiesOpen)
		{
			if (key == sf::Keyboard::Key::Escape) mapPropertiesOpen = false;
			return;
		}
		if (key == sf::Keyboard::Key::Escape)
		{
			if (editingWalkingArea) editingWalkingArea = false;
			else if (mode == Mode::Spawn) mode = modeBeforeSpawn;
			else if (ConfirmEditorClose()) window.close();
		}
		else if (key == sf::Keyboard::Key::Tab) ToggleMode(Mode::Select);
		else if (key == sf::Keyboard::Key::G) ToggleSheet();
		else if (key == sf::Keyboard::Key::P) SetMode(Mode::Spawn);
		else if (key == sf::Keyboard::Key::T) ToggleMode(Mode::Trigger);
		else if (key == sf::Keyboard::Key::B) ToggleMode(Mode::Walls);
		else if (key == sf::Keyboard::Key::Delete && (editingWalkingArea || mode == Mode::Walls)) return;
		else if (key == sf::Keyboard::Key::Delete && mode == Mode::Trigger)
		{
			if (selectedTrigger < document.map.triggers.size())
			{
				document.map.triggers.erase(document.map.triggers.begin() + selectedTrigger);
				selectedTrigger = static_cast<std::size_t>(-1);
				triggerDropdown = TriggerDropdown::None;
				draggingTrigger = creatingTrigger = false;
				resizeEdges = 0;
				document.dirty = true;
			}
		}
		else if (key == sf::Keyboard::Key::Delete && mode != Mode::Spawn)
		{
			std::optional<std::size_t> target;
			if (mode == Mode::Select && selectedObject < document.map.objects.size())
			{
				target = selectedObject;
			}
			else
			{
				const sf::Vector2i pixel = sf::Mouse::getPosition(window);
				const sf::Vector2f position = EditorPosition(window, pixel);
				if (IsMapArea(position) && !IsOverObjectPanel(position))
				{
					const sf::Vector2f worldPosition = WorldPosition(window, pixel);
					target = document.FindObjectAt(worldPosition.x, worldPosition.y);
				}
			}
			if (target)
			{
				document.RemoveObject(*target);
				selectedObject = static_cast<std::size_t>(-1);
				draggingObject = false;
			}
		}
	}
	static const RibbonButton* RibbonButtonAt(sf::Vector2f position)
	{
		for (const RibbonButton& button : RibbonButtons)
			if (button.Bounds().contains(position)) return &button;
		return nullptr;
	}
	bool RibbonButtonEnabled(const RibbonButton& button) const
	{
		return button.action != RibbonAction::ObjectType || mode == Mode::Place || mode == Mode::Select;
	}
	void CycleObjectType()
	{
		// Cycles through object types (Scenery → Ground → Wall → Npc → Scenery)
		MapObject* object = mode == Mode::Select && selectedObject < document.map.objects.size() ? &document.map.objects[selectedObject] : nullptr;
		MapObjectType& type = object ? object->type : newType;
		if (object && type == MapObjectType::Npc && (object->walkingAreaEnabled || !object->walkingCells.empty()))
		{
			if (MessageBoxW(owner, L"Beim Wechsel des Objekttyps wird die Walking Area entfernt. Fortfahren?", L"Map-Editor", MB_YESNO | MB_ICONWARNING) != IDYES) return;
			object->walkingAreaEnabled = false;
			object->walkingCells.clear();
		}
		type = type == MapObjectType::Scenery ? MapObjectType::Ground : type == MapObjectType::Ground ? MapObjectType::Wall : type == MapObjectType::Wall ? MapObjectType::Npc : MapObjectType::Scenery;
		if (object)
		{
			if (type == MapObjectType::Npc)
			{
				ApplyNpcAssetDefaults(*object);
				object->health = object->healthOverride.value_or(DefaultNpcHealth(*object));
			}
			if (type == MapObjectType::Scenery || type == MapObjectType::Ground)
			{
				object->x = SnapToGrid(object->x, 64);
				object->y = SnapToGrid(object->y, 64);
			}
			document.dirty = true;
		}
	}
	void HandleRibbonClick(sf::Vector2f position, GameState& game)
	{
		// Handles ribbon button clicks for file operations, mode switching, and asset management
		const RibbonButton* button = RibbonButtonAt(position);
		if (!button || !RibbonButtonEnabled(*button)) return;
		editingWalkingArea = false;
		triggerDropdown = TriggerDropdown::None;
		switch (button->action)
		{
		case RibbonAction::New: Open(true); break;
		case RibbonAction::Open: Open(false); break;
		case RibbonAction::Save: Save(); break;
		case RibbonAction::Apply: Apply(game); break;
		case RibbonAction::Properties: mapPropertiesOpen = true; mapWeatherOffset = 0; break;
		case RibbonAction::ReloadAssets: RefreshAssets(); break;
		case RibbonAction::SelectMode: SetMode(button->targetMode); break;
		case RibbonAction::ObjectType: CycleObjectType(); break;
		case RibbonAction::Sheet: ToggleSheet(); break;
		}
	}
	void HandlePress(const sf::Event::MouseButtonPressed& event, sf::RenderWindow& window, GameState& game)
	{
		// Handles mouse button press events for map interaction, object selection, and panel controls
		if (event.button == sf::Mouse::Button::Left)
		{
			placementDragActive = false;
			hasLastPlacementPosition = false;
			wallDragActive = false;
			lastWallPosition.reset();
		}
		const sf::Vector2f position = EditorPosition(window, event.position);
		const int x = static_cast<int>(position.x), y = static_cast<int>(position.y);
		if (renameTriggerOpen || renameNpcOpen || healthInputOpen)
		{
			if (event.button == sf::Mouse::Button::Left && y >= 460 && y < 500)
			{
				if (x >= 450 && x < 625) { if (renameTriggerOpen) ConfirmTriggerName(); else if (renameNpcOpen) ConfirmNpcName(); else ConfirmNpcHealth(); }
				else if (x >= 655 && x < 830) { renameTriggerOpen = false; renameNpcOpen = false; healthInputOpen = false; }
			}
			return;
		}
		if (pickingTarget)
		{
			if (event.button == sf::Mouse::Button::Middle && IsMapArea(position)) { panning = true; lastMouse = position; }
			else if (event.button == sf::Mouse::Button::Left && IsMapArea(position))
			{
				const sf::Vector2f pos = WorldPosition(window, event.position);
				GameState test;
				test.activeMap = targetMap;
				bool warning = IsSolidObjectBlockingPosition(test, pos.x, pos.y);
				for (const TriggerZone& zone : targetMap.triggers) warning = warning || (zone.eventName != NoTriggerEvent && IsPlayerOverlappingTrigger(zone, pos.x, pos.y));
				if (warning && MessageBoxW(owner, L"Die Zielposition liegt in einem Hindernis oder Trigger. Trotzdem wählen?", L"Map-Editor", MB_YESNO | MB_ICONWARNING) != IDYES) return;
				auto& trigger = document.map.triggers[selectedTrigger];
				if (trigger.spawnX != pos.x || trigger.spawnY != pos.y)
				{
					trigger.spawnX = pos.x; trigger.spawnY = pos.y;
					document.dirty = true;
				}
				EndTargetPick();
			}
			return;
		}
		if (mapPropertiesOpen)
		{
			if (event.button == sf::Mouse::Button::Left) HandleMapPropertiesClick(position);
			return;
		}
		if (IsOverTriggerPanel(position))
		{
			if (event.button == sf::Mouse::Button::Left) HandleTriggerPanelClick(x, y - PanelOffset);
			return;
		}
		if (IsOverObjectPanel(position))
		{
			if (event.button == sf::Mouse::Button::Left && mode == Mode::Select &&
				document.map.objects[selectedObject].type == MapObjectType::Npc && x >= 970 && x < 1270 &&
				y >= 560 + PanelOffset && y < 594 + PanelOffset)
			{
				const auto& object = document.map.objects[selectedObject];
				healthInput = object.healthOverride ? std::to_string(*object.healthOverride) : "";
				healthInputOpen = true;
				panning = draggingObject = false;
				sheetWindow.reset();
				sheetDragging = sheetPanning = false;
			}
			else if (event.button == sf::Mouse::Button::Left && mode == Mode::Select &&
				document.map.objects[selectedObject].type == MapObjectType::Npc && x >= 970 && x < 1270 &&
				y >= 435 + PanelOffset && y < 555 + PanelOffset)
			{
				auto& object = document.map.objects[selectedObject];
				bool& flag = y < 465 + PanelOffset ? object.infiniteHealth : y < 495 + PanelOffset ? object.passive :
					y < 525 + PanelOffset ? object.enemy : object.savepoint;
				flag = !flag;
				if (!object.healthOverride) object.health = DefaultNpcHealth(object);
				document.dirty = true;
			}
			else if (event.button == sf::Mouse::Button::Left && mode == Mode::Select &&
				document.map.objects[selectedObject].type == MapObjectType::Npc && x >= 970 && x < 1270 && y >= 270 + PanelOffset && y < 300 + PanelOffset)
			{
				auto& object = document.map.objects[selectedObject];
				object.walkingAreaEnabled = !object.walkingAreaEnabled;
				document.dirty = true;
			}
			else if (event.button == sf::Mouse::Button::Left && mode == Mode::Select &&
				document.map.objects[selectedObject].type == MapObjectType::Npc && x >= 970 && x < 1270 && y >= 305 + PanelOffset && y < 337 + PanelOffset)
			{
				editingWalkingArea = !editingWalkingArea;
				draggingObject = false;
			}
			else if (event.button == sf::Mouse::Button::Left && mode == Mode::Select &&
				document.map.objects[selectedObject].type == MapObjectType::Npc && x >= 970 && x < 1270 && y >= 230 + PanelOffset && y < 262 + PanelOffset)
			{
				const auto& name = document.map.objects[selectedObject].npcName;
				npcNameInput = sf::String::fromUtf8(name.begin(), name.end());
				renameNpcOpen = true;
				panning = draggingObject = false;
				sheetWindow.reset();
				sheetDragging = sheetPanning = false;
			}
			else if (event.button == sf::Mouse::Button::Left && mode == Mode::Select &&
				document.map.objects[selectedObject].type == MapObjectType::Npc && x >= 970 && x < 1270 && y >= 390 + PanelOffset && y < 424 + PanelOffset)
			{
				EditNpcDialogue();
			}
			else if (event.button == sf::Mouse::Button::Left && x >= 970 && x < 1270 && y >= 150 + PanelOffset && y < 180 + PanelOffset)
			{
				if (mode == Mode::Select)
				{
					auto& object = document.map.objects[selectedObject];
					object.solid = !object.solid;
					document.dirty = true;
				}
				else newSolid = !newSolid;
			}
			return;
		}
		if (event.button == sf::Mouse::Button::Middle && IsMapArea(position))
		{ panning = true; lastMouse = position; lastWallPosition.reset(); return; }
		if (event.button != sf::Mouse::Button::Left) return;
		if (position.y < MapTop)
		{
			HandleRibbonClick(position, game);
			return;
		}
		triggerDropdown = TriggerDropdown::None;
		if (IsBrowserArea(position) && y >= BrowserFirstRow && y < BrowserFirstRow + BrowserRows * BrowserRowHeight)
		{
			const std::size_t index = static_cast<std::size_t>(browser.offset + (y - BrowserFirstRow) / BrowserRowHeight);
			if (index < browser.visible.size())
			{
				const auto entry = browser.visible[index];
				if (entry.folder) browser.Toggle(entry.path);
				else
				{
					SetMode(Mode::Place);
					const bool wasNpc = std::filesystem::path(browser.selected).parent_path().generic_string() == "Assets/Sprites/Characters";
					const bool isNpc = std::filesystem::path(entry.path).parent_path().generic_string() == "Assets/Sprites/Characters";
					if (isNpc) newType = MapObjectType::Npc;
					else if (wasNpc && newType == MapObjectType::Npc) newType = MapObjectType::Scenery;
					browser.selected = entry.path;
					brushTile = sheetDragging = false;
					sheetScrollX = sheetScrollY = 0.0f;
					placementDragActive = true;
				}
			}
			return;
		}
		if (!IsMapArea(position) || document.path.empty()) return;
		const sf::Vector2f pos = WorldPosition(window, event.position);
		if (mode == Mode::Walls)
		{
			const auto cell = WallCellAt(pos);
			if (!cell) { Error("Diese Rasterposition liegt außerhalb des unterstützten Bereichs."); return; }
			const auto& cells = document.map.wallCells;
			wallDragAdds = std::find(cells.begin(), cells.end(), *cell) == cells.end();
			wallDragActive = true;
			PaintWallTo(pos);
			return;
		}
		if (editingWalkingArea && mode == Mode::Select && selectedObject < document.map.objects.size() &&
			document.map.objects[selectedObject].type == MapObjectType::Npc)
		{
			const float cellX = std::floor(pos.x / 64.0f), cellY = std::floor(pos.y / 64.0f);
			if (!std::isfinite(cellX) || !std::isfinite(cellY) || cellX < -1000000.0f || cellX > 1000000.0f || cellY < -1000000.0f || cellY > 1000000.0f ||
				std::abs(pos.x) >= 64000000.0f || std::abs(pos.y) >= 64000000.0f)
			{ Error("Diese Rasterposition liegt außerhalb des unterstützten Bereichs."); return; }
			const WalkingCell cell{ static_cast<int>(cellX), static_cast<int>(cellY) };
			auto& cells = document.map.objects[selectedObject].walkingCells;
			const auto found = std::find(cells.begin(), cells.end(), cell);
			if (found != cells.end()) cells.erase(found);
			else if (cells.size() < 4096) cells.push_back(cell);
			else { Error("Eine Walking Area darf höchstens 4096 Felder enthalten."); return; }
			document.dirty = true;
			return;
		}
		if (mode == Mode::Spawn) { spawn = pos; mode = modeBeforeSpawn; return; }
		if (mode == Mode::Trigger)
		{
			if (selectedTrigger < document.map.triggers.size())
			{
				const auto& trigger = document.map.triggers[selectedTrigger];
				const bool moveSelected = (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RShift)) &&
					pos.x >= trigger.x && pos.x <= trigger.x + trigger.width && pos.y >= trigger.y && pos.y <= trigger.y + trigger.height;
				if (moveSelected)
				{
					triggerOffset = { pos.x - trigger.x, pos.y - trigger.y };
					draggingTrigger = true;
					return;
				}
				resizeEdges = TriggerEdgesAt(trigger, pos);
				if (resizeEdges)
				{
					resizeStart = pos;
					resizePosition = { trigger.x, trigger.y };
					resizeSize = { trigger.width, trigger.height };
					return;
				}
			}
			const auto existing = document.FindTriggerAt(pos.x, pos.y);
			if (existing)
			{
				selectedTrigger = *existing;
				const auto& trigger = document.map.triggers[selectedTrigger];
				triggerOffset = { pos.x - trigger.x, pos.y - trigger.y };
				draggingTrigger = true;
			}
			else
			{
				std::size_t number = 1; std::string id;
				do { id = "trigger_" + std::to_string(number++); } while (document.HasUsedTriggerId(id));
				document.map.triggers.push_back({ id, pos.x, pos.y, 64.0f, 64.0f, "screen_shake", false });
				selectedTrigger = document.map.triggers.size() - 1;
				triggerAnchor = pos; creatingTrigger = true; document.dirty = true;
			}
			return;
		}
		if (mode == Mode::Select)
		{
			const auto object = document.FindObjectAt(pos.x, pos.y);
			selectedObject = object.value_or(static_cast<std::size_t>(-1));
			draggingObject = object.has_value();
			return;
		}
		if (browser.selected.empty()) { Error("Bitte zuerst ein Sprite auswählen."); return; }
		PlaceSelectedSprite(pos);
	}
	static const char* TypeName(MapObjectType type)
	{
		// Returns the English name string for a map object type
		return type == MapObjectType::Ground ? "ground" : type == MapObjectType::Wall ? "wall" : type == MapObjectType::Npc ? "npc" : "scenery";
	}
	std::string ObjectTypeHelp() const
	{
		// Returns a help text describing the current object type and its properties
		const MapObject* object = mode == Mode::Select && selectedObject < document.map.objects.size() ? &document.map.objects[selectedObject] : nullptr;
		const MapObjectType type = object ? object->type : newType;
		const std::string prefix = std::string(TypeName(type)) + " - ";
		switch (type)
		{
		case MapObjectType::Scenery: return prefix + "Deko; Positionen beim Platzieren/Verschieben im 64-Pixel-Raster. Kollision nur über Solid.";
		case MapObjectType::Ground: return prefix + "Bodenobjekt; Positionen im 64-Pixel-Raster. Kollision nur über Solid.";
		case MapObjectType::Wall: return prefix + "Barriere ohne Rasterbindung; blockiert nur, wenn Solid aktiv ist.";
		case MapObjectType::Npc: return prefix + "Charakterkategorie ohne Rasterbindung; Kollision nur über Solid.";
		}
		return prefix;
	}
	void HandleMapPropertiesClick(sf::Vector2f position)
	{
		// Handles clicks on the map properties panel to set default ground or weather
		if (position.x < 420.0f || position.x >= 860.0f || position.y < 140.0f || position.y >= 660.0f || position.y < 188.0f)
		{
			mapPropertiesOpen = false;
			return;
		}
		if (position.x >= 440.0f && position.x < 820.0f && position.y >= 250.0f && position.y < 288.0f)
		{
			if (document.path.empty() || browser.selected.empty())
				Error("Bitte zuerst eine Karte öffnen oder erstellen und ein Sprite im Asset-Browser auswählen.");
			else if (IsMultiTileBrush()) Error("Bitte genau ein Tile als Standardboden auswählen.");
			else
			{
				std::optional<GroundTile> tile;
				if (brushTile) tile = GroundTile{ brushRect.position.x, brushRect.position.y, brushRect.size.x, brushRect.size.y };
				if (document.map.defaultGroundPath != browser.selected || document.map.defaultGroundTile != tile)
				{
					document.map.defaultGroundPath = browser.selected;
					document.map.defaultGroundTile = tile;
					document.dirty = true;
				}
			}
			return;
		}
		if (position.x >= 440.0f && position.x < 820.0f && position.y >= 330.0f && position.y < 600.0f)
		{
			const int row = static_cast<int>((position.y - 330.0f) / 30.0f);
			const int index = mapWeatherOffset + row;
			const auto& weather = GetWeatherEffectDefinitions();
			if (index >= 0 && index <= static_cast<int>(weather.size()))
			{
				const std::string selected = index == 0 ? "none" : weather[static_cast<std::size_t>(index - 1)].id;
				if (document.path.empty()) Error("Bitte zuerst eine Karte oeffnen oder erstellen.");
				else if (document.map.defaultWeather != selected)
				{
					document.map.defaultWeather = selected;
					document.dirty = true;
				}
			}
		}
	}
	void DrawMapPropertiesPanel(sf::RenderWindow& window, const sf::Font& font) const
	{
		// Draws the map properties panel showing default ground, weather settings, and related controls
		if (!mapPropertiesOpen) return;
		auto rectangle = [&](float x, float y, float width, float height, sf::Color color)
		{
			sf::RectangleShape shape({ width, height });
			shape.setPosition({ x, y });
			shape.setFillColor(color);
			window.draw(shape);
		};
		rectangle(420, 140, 440, 520, sf::Color(28, 31, 37, 250));
		rectangle(420, 140, 440, 48, sf::Color(48, 52, 60));
		Label(window, font, "MAP EIGENSCHAFTEN", 440, 155, 18);
		Label(window, font, "Schließen (Esc)", 710, 157, 12);
		Label(window, font, "Standardboden", 440, 195, 14);
		std::string ground = document.map.defaultGroundPath.empty() ? "Kein Boden gesetzt" : "Aktuell: " + document.map.defaultGroundPath;
		if (ground.size() > 54) ground = "..." + ground.substr(ground.size() - 51);
		Label(window, font, ground, 440, 211, 11);
		std::string selectedSprite = browser.selected.empty() ? "Kein Sprite ausgewählt" : IsMultiTileBrush() ? "Mehrere Tiles ausgewählt" : brushTile ?
			"Tile: " + std::to_string(brushRect.position.x) + "," + std::to_string(brushRect.position.y) + " (" +
			std::to_string(brushRect.size.x) + "x" + std::to_string(brushRect.size.y) + ")" : "Ganzes Sprite ausgewählt";
		Label(window, font, selectedSprite, 440, 228, 11);
		rectangle(440, 252, 380, 34, sf::Color(65, 70, 80));
		Label(window, font, "Auswahl als Boden setzen", 450, 261, 13);
		Label(window, font, "Standardwetter (Mausrad zum Scrollen)", 440, 300, 14);
		const auto& weather = GetWeatherEffectDefinitions();
		const int weatherCount = static_cast<int>(weather.size()) + 1;
		const int visibleRows = (std::min)(9, weatherCount);
		for (int row = 0; row < visibleRows; ++row)
		{
			const int index = mapWeatherOffset + row;
			const std::string id = index == 0 ? "none" : weather[static_cast<std::size_t>(index - 1)].id;
			const bool selected = id == document.map.defaultWeather;
			rectangle(440, static_cast<float>(330 + row * 30), 380, 28,
				selected ? sf::Color(70, 105, 110) : sf::Color(55, 59, 67));
			Label(window, font, index == 0 ? "Kein Wetter (none)" : id, 450, static_cast<float>(337 + row * 30), 13);
		}
		if (weatherCount > visibleRows)
			Label(window, font, std::to_string(mapWeatherOffset + 1) + "-" + std::to_string(mapWeatherOffset + visibleRows) + " / " + std::to_string(weatherCount), 440, 610, 12);
	}
	static void Label(sf::RenderTarget& target, const sf::Font& font, const std::string& text, float x, float y, unsigned int size = 14, sf::Color color = sf::Color::White)
	{
		// Draws a text label at the specified position with the given font size and color
		sf::Text label(font, sf::String::fromUtf8(text.begin(), text.end()), size);
		label.setPosition({ x, y });
		label.setFillColor(color);
		target.draw(label);
	}
	static void FillRect(sf::RenderTarget& target, sf::FloatRect bounds, sf::Color color)
	{
		// Draws a filled rectangle at the specified position with the given color
		sf::RectangleShape rect(bounds.size);
		rect.setPosition(bounds.position);
		rect.setFillColor(color);
		target.draw(rect);
	}
	std::string TooltipAt(sf::Vector2f position) const
	{
		if (pickingTarget || renameTriggerOpen || renameNpcOpen || healthInputOpen) return {};
		if (mapPropertiesOpen)
		{
			if (position.x >= 420.0f && position.x < 860.0f && position.y >= 140.0f && position.y < 660.0f)
			{
				if (position.y >= 188.0f && position.y < 250.0f)
					return "Standardboden: Wähle links ein Sprite oder ein einzelnes Sheet-Tile und klicke dann auf 'Auswahl als Boden setzen'.";
				if (position.y >= 250.0f && position.y < 288.0f)
					return "Übernimmt das ausgewählte Sprite oder Tile als wiederholten Standardboden dieser Karte.";
				if (position.y >= 300.0f && position.y < 330.0f)
					return "Standardwetter gilt für die gesamte Karte. Mit 'Kein Wetter' wird kein Wettereffekt gestartet.";
				if (position.y >= 330.0f && position.y < 600.0f)
					return "Wählt den Wettereffekt, der beim Laden dieser Karte aktiv ist. Mit dem Mausrad durch die Liste scrollen.";
				return "Karteneigenschaften schließen: Esc oder außerhalb des Fensters klicken.";
			}
			return {};
		}

		if (const RibbonButton* button = RibbonButtonAt(position))
		{
			if (!RibbonButtonEnabled(*button)) return "Nur im Platzier- oder Auswahlmodus verfügbar.";
			return button->action == RibbonAction::ObjectType ? ObjectTypeHelp() : button->help;
		}

		if (IsOverTriggerPanel(position))
		{
			const float y = position.y - PanelOffset;
			if (position.x >= 1165.0f && y >= 75.0f && y < 100.0f)
				return "Benennt die ausgewählte Triggerzone um. Die ID wird auch für ihre Monologue-Datei verwendet.";
			if (y >= 150.0f && y < 180.0f)
				return "Wählt die Zielkarte für dieses Ereignis. 'Kein Ereignis' entfernt das bisherige Trigger-Ereignis.";
			if (y >= 205.0f && y < 235.0f)
				return "Wählt einen Bildschirm- oder Magieeffekt beim Betreten. Pro Trigger ist nur ein Ereignis möglich.";
			if (y >= 260.0f && y < 290.0f)
				return "Wählt das Wetter beim Betreten. 'weather_none' schaltet Wetter aus; 'Kein Ereignis' entfernt das Ereignis.";
			if (triggerDropdown != TriggerDropdown::None && y >= 300.0f && y < 492.0f)
				return "Klickt einen Eintrag, um ihn als einziges Ereignis dieser Zone festzulegen. Mausrad scrollt die Liste.";
			if (triggerDropdown == TriggerDropdown::None && y >= 340.0f && y < 374.0f)
				return "Wählt durch Klick auf die Zielkarte die Position, an der der Spieler nach dem Kartenwechsel erscheint.";
			if (triggerDropdown == TriggerDropdown::None && y >= 400.0f && y < 434.0f)
				return "Setzt das Ereignis auf Monologue und erstellt oder öffnet die passende Dialoguedatei.";
			if (triggerDropdown == TriggerDropdown::None && y >= 450.0f && y < 484.0f)
				return "Öffnet die Dialoguedatei dieser Triggerzone zum Bearbeiten.";
			if (y >= 530.0f && y < 555.0f)
				return "Laesst die Triggerzone sichtbar pulsieren. Die Anzeige bleibt auch im Release-Build aktiv.";
			if (y >= 620.0f && y < 650.0f)
				return "Umschalt halten und innerhalb der Zone ziehen, um sie auch am Rand zu verschieben.";
			return "Triggerzone: auf der Karte anklicken oder ziehen zum Erstellen, innen ziehen zum Bewegen und Rand ziehen zum Größenändern.";
		}

		if (IsOverObjectPanel(position))
		{
			const float y = position.y - PanelOffset;
			const bool hasObject = mode == Mode::Select && selectedObject < document.map.objects.size();
			const MapObject* object = hasObject ? &document.map.objects[selectedObject] : nullptr;
			if (y >= 150.0f && y < 180.0f)
				return "Solid blockiert die Spielerfigur bei Kollisionen. Das Flag ist unabhaengig vom Objekttyp.";
			if (object && object->type == MapObjectType::Npc)
			{
				if (y >= 230.0f && y < 262.0f)
					return "Legt den optionalen Anzeigenamen des NPCs fest. Ein leerer Name blendet die Namenszeile aus.";
				if (y >= 270.0f && y < 300.0f)
					return "Aktiviert die begrenzte Walking Area des NPCs. Felder werden beim Betreten des Bearbeitungsmodus angezeigt.";
				if (y >= 305.0f && y < 337.0f)
					return "Klickt Rasterfelder auf der Karte an, um den Bewegungsbereich des NPCs hinzuzufuegen oder zu entfernen.";
				if (y >= 390.0f && y < 424.0f)
					return "Erstellt oder öffnet die Begrüßungs-Dialogdatei für diesen NPC.";
				if (y >= 435.0f && y < 465.0f)
					return "Der NPC kann nicht besiegt werden und behaelt seine Gesundheit dauerhaft.";
				if (y >= 465.0f && y < 495.0f)
					return "Passive NPCs greifen nicht an. Nicht-passive Gegner verfolgen den Spieler und nutzen vorhandene Angriffsanimationen; noch ohne Spielerschaden.";
				if (y >= 495.0f && y < 525.0f)
					return "Markiert den NPC als Gegner, der von Spielerangriffen getroffen werden kann.";
				if (y >= 525.0f && y < 555.0f)
					return "Erlaubt diesem NPC, nach dem letzten Begrüßungsabsatz eine Übernachtung mit Spielstandspeicherung anzubieten.";
			}
			return "Eigenschaften des ausgewählten Objekts.";
		}

		if (IsBrowserArea(position))
		{
			if (position.y >= BrowserFirstRow && position.y < BrowserFirstRow + BrowserRows * BrowserRowHeight)
			{
				const int row = static_cast<int>((position.y - BrowserFirstRow) / BrowserRowHeight);
				const std::size_t index = static_cast<std::size_t>(browser.offset + row);
				if (index < browser.visible.size())
				{
					const auto& entry = browser.visible[index];
					const auto utf8Path = sf::String(std::filesystem::path(entry.path).wstring()).toUtf8();
					const std::string path(utf8Path.begin(), utf8Path.end());
					return entry.folder ? "Ordner: " + path + (browser.IsExpanded(entry.path) ? " (zum Zuklappen klicken)" : " (zum Öffnen klicken)") :
						"Sprite: " + path + ". Anklicken wählt es zum Platzieren aus.";
				}
			}
			return "Sprite-Browser: Ordner öffnen, ein Sprite auswählen und es im Platziermodus auf die Karte setzen.";
		}

		if (IsMapArea(position) && !document.path.empty())
		{
			if (mode == Mode::Place)
				return browser.selected.empty() ? "Wähle zuerst links ein Sprite aus. Danach klicken oder ziehen, um es zu platzieren." :
					"Klickt oder zieht, um das ausgewählte Sprite zu platzieren. Deko und Boden rasten auf dem 64-Pixel-Raster ein.";
			if (mode == Mode::Select)
				return editingWalkingArea ? "Walking Area: Rasterfelder anklicken, um sie hinzuzufuegen oder zu entfernen. Esc beendet die Bearbeitung." :
				"Klickt ein Objekt an, um es auszuwählen; zieht es zum Verschieben. Entf löscht das ausgewählte Objekt.";
			if (mode == Mode::Trigger)
				return "Trigger: auf freier Fläche klicken und ziehen zum Erstellen. Innen ziehen bewegt, am Rand ziehen ändert die Größe.";
			if (mode == Mode::Walls)
				return "Klicken oder ziehen: Wandfelder hinzufuegen oder entfernen. Das erste Feld bestimmt den Pinselmodus.";
			return "Klickt auf die Karte, um den Startpunkt für 'Im Spiel übernehmen' festzulegen. Esc kehrt zum vorherigen Modus zurück.";
		}
		return {};
	}
	static sf::String WrapTooltip(const std::string& value)
	{
		// Wraps tooltip text at specified column widths for multi-line display
		sf::String wrapped;
		std::size_t column = 0;
		for (const char32_t character : sf::String::fromUtf8(value.begin(), value.end()))
		{
			if (character == U'\n') { wrapped += character; column = 0; }
			else
			{
				if (column >= 52 && character == U' ') { wrapped += U'\n'; column = 0; }
				else if (column >= 58) { wrapped += U'\n'; column = 0; }
				wrapped += character;
				++column;
			}
		}
		return wrapped;
	}
	void DrawTooltip(sf::RenderWindow& window, const sf::Font& font, sf::Vector2f position, const std::string& message) const
	{
		// Draws a tooltip at the specified position with wrapped text
		const sf::String wrapped = WrapTooltip(message);
		sf::Text text(font, wrapped, 12);
		const sf::Vector2f textSize = text.getLocalBounds().size;
		const float width = textSize.x + 16.0f, height = textSize.y + 12.0f;
		float x = position.x + 14.0f, y = position.y + 18.0f;
		if (x + width > EditorWidth) x = position.x - width - 14.0f;
		if (y + height > EditorHeight) y = position.y - height - 12.0f;
		x = std::clamp(x, 4.0f, EditorWidth - width - 4.0f);
		y = std::clamp(y, 4.0f, EditorHeight - height - 4.0f);
		FillRect(window, { { x, y }, { width, height } }, sf::Color(25, 30, 39, 248));
		text.setPosition({ x + 8.0f, y + 6.0f });
		text.setFillColor(sf::Color(245, 247, 250));
		window.draw(text);
	}
	void DrawRibbon(sf::RenderWindow& window, const sf::Font& font) const
	{
		// Draws the ribbon bar at the top of the editor with file, map, and tool buttons
		const sf::Color ink(29, 47, 70), muted(76, 96, 119), divider(195, 207, 220), accent(35, 94, 157);
		FillRect(window, { { 0, 0 }, { EditorWidth, MapTop } }, sf::Color(240, 244, 249));
		FillRect(window, { { 0, 63 }, { EditorWidth, MapTop - 63 } }, sf::Color(225, 235, 247));
		FillRect(window, { { 0, 62 }, { EditorWidth, 1 } }, divider);
		FillRect(window, { { 0, MapTop - 1 }, { EditorWidth, 1 } }, divider);
		if (pickingTarget)
		{
			Label(window, font, "Zielkarte: " + document.map.triggers[selectedTrigger].eventName.substr(5), 10, 16, 18, ink);
			Label(window, font, "Klick: Zielposition setzen. Esc: abbrechen. WASD/Pfeile oder Mitteltaste: Ansicht bewegen. Mausrad: Zoom.", 10, 66, 14, ink);
			return;
		}
		const RibbonButton* hovered = !mapPropertiesOpen && !renameTriggerOpen && !renameNpcOpen && !healthInputOpen && window.hasFocus() ?
			RibbonButtonAt(EditorPosition(window, sf::Mouse::getPosition(window))) : nullptr;
		const RibbonButton* activeMode = nullptr;
		for (const RibbonButton& button : RibbonButtons)
		{
			const bool active = button.action == RibbonAction::SelectMode && mode == button.targetMode;
			const bool checked = active || (button.action == RibbonAction::Sheet && sheetWindow);
			const bool enabled = RibbonButtonEnabled(button);
			if (active) activeMode = &button;
			const auto bounds = button.Bounds();
			FillRect(window, bounds, checked ? accent : enabled && hovered == &button ? sf::Color(222, 234, 249) : divider);
			if (!checked)
				FillRect(window, { bounds.position + sf::Vector2f(1, 1), bounds.size - sf::Vector2f(2, 2) },
					enabled && hovered == &button ? sf::Color(222, 234, 249) : enabled ? sf::Color::White : sf::Color(235, 239, 244));
			const std::string label = button.label;
			sf::Text text(font, sf::String::fromUtf8(label.begin(), label.end()), 13);
			if (text.getLocalBounds().size.x > bounds.size.x - 8.0f) text.setCharacterSize(11);
			const auto textBounds = text.getLocalBounds();
			text.setPosition(bounds.position + (bounds.size - textBounds.size) * 0.5f - textBounds.position);
			text.setFillColor(checked ? sf::Color::White : enabled ? ink : muted);
			window.draw(text);
		}
		for (float x : { 235.0f, 510.0f, 942.0f })
			FillRect(window, { { x, 7 }, { 1, 48 } }, divider);
		Label(window, font, "DATEI", 10, 45, 11, muted);
		Label(window, font, "KARTE", 244, 45, 11, muted);
		Label(window, font, "BEARBEITUNGSMODUS", 519, 45, 11, muted);
		Label(window, font, "WERKZEUGE", 951, 45, 11, muted);
		const RibbonButton* hint = hovered ? hovered : activeMode;
		if (hint)
		{
			std::string description = RibbonButtonEnabled(*hint) ? hint->help : "Verfügbar beim Platzieren oder Auswählen von Objekten.";
			if (hint->action == RibbonAction::ObjectType && RibbonButtonEnabled(*hint))
				description = ObjectTypeHelp();
			Label(window, font, std::string(hint->label) + ": " + description, 10, 66, 14, ink);
		}
	}
	void DrawObjectPanel(sf::RenderWindow& window, const sf::Font& font) const
	{
		// Draws the object properties panel showing selected object details and editable fields
		if (!ObjectPanelVisible()) return;
		const MapObject* object = mode == Mode::Select ? &document.map.objects[selectedObject] : nullptr;
		const bool solid = object ? object->solid : newSolid;
		FillRect(window, PropertiesBounds(ObjectPanelHeight()), sf::Color(35, 38, 45, 245));
		std::string title = object ? "OBJEKT: " + object->id : "NEUE OBJEKTE";
		if (title.size() > 33) title = title.substr(0, 30) + "...";
		Label(window, font, title, 970, 80 + PanelOffset, 14);
		Label(window, font, std::string("Typ: ") + TypeName(object ? object->type : newType), 970, 105 + PanelOffset, 13);
		FillRect(window, { { 970, 152 + PanelOffset }, { 20, 20 } }, sf::Color(185, 190, 195));
		FillRect(window, { { 972, 154 + PanelOffset }, { 16, 16 } }, solid ? sf::Color(70, 145, 150) : sf::Color(35, 38, 45));
		if (solid) Label(window, font, "X", 975, 152 + PanelOffset, 14);
		Label(window, font, "Solid aktivieren", 998, 153 + PanelOffset, 14);
		Label(window, font, "Blockiert die Spielerfigur bei", 970, 190 + PanelOffset, 13);
		Label(window, font, "Kollision; unabhaengig vom Typ.", 970, 208 + PanelOffset, 13);
		if (!object) Label(window, font, "Vorgabe für neu platzierte Objekte.", 970, 236 + PanelOffset, 13);
		else if (object->type == MapObjectType::Npc)
		{
			FillRect(window, { { 970, 230 + PanelOffset }, { 300, 32 } }, sf::Color(65, 70, 80));
			sf::Text name(font, sf::String::fromUtf8(object->npcName.begin(), object->npcName.end()), 13);
			name.setString(sf::String("Name: ") + (object->npcName.empty() ? sf::String("(kein Name)") : name.getString()));
			while (name.getLocalBounds().size.x > 280.0f && name.getCharacterSize() > 8) name.setCharacterSize(name.getCharacterSize() - 1);
			name.setPosition({ 978, 238 + PanelOffset });
			window.draw(name);
			FillRect(window, { { 970, 272 + PanelOffset }, { 20, 20 } }, sf::Color(185, 190, 195));
			FillRect(window, { { 972, 274 + PanelOffset }, { 16, 16 } }, object->walkingAreaEnabled ? sf::Color(70, 145, 150) : sf::Color(35, 38, 45));
			if (object->walkingAreaEnabled) Label(window, font, "X", 975, 272 + PanelOffset, 14);
			Label(window, font, "Walking Area aktivieren", 998, 273 + PanelOffset, 14);
			FillRect(window, { { 970, 305 + PanelOffset }, { 300, 32 } }, editingWalkingArea ? sf::Color(53, 79, 111) : sf::Color(65, 70, 80));
			Label(window, font, editingWalkingArea ? "Fertig (Esc)" : "Fläche bearbeiten", 978, 313 + PanelOffset, 13);
			Label(window, font, "Rasterfelder anklicken: an / aus", 970, 344 + PanelOffset, 12);
			Label(window, font, "Startfeld des NPCs muss markiert sein.", 970, 360 + PanelOffset, 12);
			FillRect(window, { { 970, 390 + PanelOffset }, { 300, 34 } }, sf::Color(65, 70, 80));
			Label(window, font, "Dialoguedatei erstellen / bearbeiten", 978, 399 + PanelOffset, 13);
			auto checkbox = [&](float y, bool checked, const char* text)
			{
				FillRect(window, { { 970, y + PanelOffset }, { 20, 20 } }, sf::Color(185, 190, 195));
				FillRect(window, { { 972, y + 2 + PanelOffset }, { 16, 16 } }, checked ? sf::Color(70, 145, 150) : sf::Color(35, 38, 45));
				if (checked) Label(window, font, "X", 975, y + PanelOffset, 14);
				Label(window, font, text, 998, y + 1 + PanelOffset, 14);
			};
			checkbox(435, object->infiniteHealth, "Unendlich leben");
			checkbox(465, object->passive, "Passiv (greift nicht an)");
			checkbox(495, object->enemy, "Enemy");
			checkbox(525, object->savepoint, "Savepoint");
			FillRect(window, { { 970, 560 + PanelOffset }, { 300, 34 } }, sf::Color(65, 70, 80));
			const std::string hp = object->healthOverride ? std::to_string(*object->healthOverride) + " (eigen)" : std::to_string(DefaultNpcHealth(*object)) + " (Standard)";
			Label(window, font, "HP: " + hp + " - bearbeiten", 978, 569 + PanelOffset, 13);
		}
	}
	void DrawTriggerPanel(sf::RenderWindow& window, const sf::Font& font) const
	{
		// Draws the trigger panel showing trigger zone details, event settings, and glow toggle
		if (!TriggerPanelVisible()) return;
		const auto& trigger = document.map.triggers[selectedTrigger];
		auto rectangle = [&](float x, float y, float width, float height, sf::Color color)
		{
			FillRect(window, { { x, y + PanelOffset }, { width, height } }, color);
		};
		auto panelLabel = [&](const std::string& text, float x, float y, unsigned int size)
		{
			Label(window, font, text, x, y + PanelOffset, size);
		};
		auto shortText = [](const std::string& text)
		{
			return text.size() > 30 ? text.substr(0, 27) + "..." : text;
		};
		FillRect(window, PropertiesBounds(590.0f), sf::Color(35, 38, 45, 245));
		const bool noEvent = trigger.eventName == NoTriggerEvent;
		const bool mapEvent = trigger.eventName.starts_with("Load_");
		const bool weatherEvent = trigger.eventName.starts_with("weather_");
		const bool dialogueEvent = trigger.eventName == DialogueTriggerEvent;
		const std::string title = trigger.id.size() > 15 ? trigger.id.substr(0, 12) + "..." : trigger.id;
		panelLabel("TRIGGER: " + title, 970, 80, 14);
		rectangle(1165, 75, 105, 25, sf::Color(65, 70, 80));
		panelLabel("Umbenennen", 1170, 80, 12);
		panelLabel("Ereignis: " + (noEvent ? std::string("Kein Ereignis") : shortText(trigger.eventName)), 970, 105, 13);
		panelLabel("Kartenwechsel", 970, 130, 13);
		rectangle(970, 150, 300, 30, sf::Color(65, 70, 80));
		panelLabel(noEvent ? "Kein Ereignis  v" : mapEvent ? shortText(trigger.eventName.substr(5)) + "  v" : "Karte auswählen  v", 978, 156, 13);
		panelLabel("Effekte", 970, 185, 13);
		rectangle(970, 205, 300, 30, sf::Color(65, 70, 80));
		panelLabel(noEvent ? "Kein Ereignis  v" : !mapEvent && !weatherEvent && !dialogueEvent ? shortText(trigger.eventName) + "  v" : "Effekt auswählen  v", 978, 211, 13);
		panelLabel("Wetter", 970, 240, 13);
		rectangle(970, 260, 300, 30, sf::Color(65, 70, 80));
		panelLabel(noEvent ? "Kein Ereignis  v" : weatherEvent ? shortText(trigger.eventName.substr(8)) + "  v" : "Wetter auswählen  v", 978, 266, 13);
		if (triggerDropdown != TriggerDropdown::None)
		{
			for (int row = 0; row < 8 && dropdownOffset + row < static_cast<int>(dropdownEntries.size()); ++row)
			{
				const auto& entry = dropdownEntries[static_cast<std::size_t>(dropdownOffset + row)];
				const float y = static_cast<float>(300 + row * 24);
				rectangle(970, y, 300, 23, entry == trigger.eventName ? sf::Color(70, 105, 110) : sf::Color(60, 64, 72));
				const std::string label = entry == NoTriggerEvent ? "Kein Ereignis" :
					triggerDropdown == TriggerDropdown::Maps ? entry.substr(5) :
					triggerDropdown == TriggerDropdown::Weather ? entry.substr(8) : entry;
				panelLabel(shortText(label), 978, y + 3, 13);
			}
			panelLabel("Mausrad: Liste scrollen", 970, 500, 12);
		}
		else
		{
			panelLabel("Ein Trigger hat höchstens ein Ereignis.", 970, 300, 13);
			if (mapEvent)
			{
				panelLabel("Zielposition: " + std::to_string(trigger.spawnX) + ", " + std::to_string(trigger.spawnY), 970, 320, 12);
				rectangle(970, 340, 300, 34, sf::Color(65, 70, 80));
				panelLabel("Zielposition auf Karte wählen", 978, 349, 13);
			}
			rectangle(970, 400, 300, 34, dialogueEvent ? sf::Color(70, 105, 110) : sf::Color(65, 70, 80));
			panelLabel("Dialogue (Monologue)", 978, 409, 13);
			if (dialogueEvent)
			{
				rectangle(970, 450, 300, 34, sf::Color(65, 70, 80));
				panelLabel("Dialoguedatei erstellen / bearbeiten", 978, 459, 13);
				panelLabel(shortText(trigger.id + ".json") + " | monologue", 970, 493, 12);
			}
		}
		rectangle(970, 530, 20, 20, sf::Color(185, 190, 195));
		rectangle(972, 532, 16, 16, trigger.glow ? sf::Color(70, 145, 150) : sf::Color(35, 38, 45));
		if (trigger.glow) panelLabel("X", 975, 530, 14);
		panelLabel("Glow aktivieren", 998, 531, 14);
		panelLabel("Laesst die Zone sichtbar pulsieren,", 970, 563, 13);
		panelLabel("auch im Release. Nur Darstellung;", 970, 581, 13);
		panelLabel("ändert weder Ereignis noch Kollision.", 970, 599, 13);
		panelLabel("Umschalt + Ziehen: auch am Rand bewegen.", 970, 632, 12);
	}
	void DrawRenameTriggerDialogue(sf::RenderWindow& window, const sf::Font& font) const
	{
		// Draws the rename dialogue window for triggers or NPC names
		if (!renameTriggerOpen && !renameNpcOpen && !healthInputOpen) return;
		auto rectangle = [&](float x, float y, float width, float height, sf::Color color)
		{
			sf::RectangleShape shape({ width, height }); shape.setPosition({ x, y }); shape.setFillColor(color); window.draw(shape);
		};
		rectangle(420, 270, 440, 250, sf::Color(28, 31, 37, 250));
		rectangle(420, 270, 440, 48, sf::Color(48, 52, 60));
		Label(window, font, healthInputOpen ? "NPC-HP" : renameNpcOpen ? "NPC-NAME" : "TRIGGER UMBENENNEN", 440, 285, 18);
		Label(window, font, healthInputOpen ? "Positive HP eingeben; leer = Standard:" : renameNpcOpen ? "Anzeigename (bis zu 32 Zeichen, leer = kein Name):" : "Name (Buchstaben, Ziffern, _ und -):", 450, 335, 14);
		rectangle(450, 365, 380, 36, sf::Color(65, 70, 80));
		if (healthInputOpen) Label(window, font, healthInput + "_", 458, 374, 14);
		else if (renameNpcOpen)
		{
			sf::Text input(font, npcNameInput + sf::String("_"), 14);
			while (input.getLocalBounds().size.x > 360.0f && input.getCharacterSize() > 8) input.setCharacterSize(input.getCharacterSize() - 1);
			input.setPosition({ 458, 374 });
			window.draw(input);
		}
		else
		{
			const std::string visible = triggerNameInput.size() > 38 ? "..." + triggerNameInput.substr(triggerNameInput.size() - 35) : triggerNameInput;
			Label(window, font, visible + "_", 458, 374, 14);
		}
		Label(window, font, "Enter: Übernehmen | Esc: Abbrechen", 450, 420, 13);
		rectangle(450, 460, 175, 40, sf::Color(70, 105, 110));
		rectangle(655, 460, 175, 40, sf::Color(65, 70, 80));
		Label(window, font, "Übernehmen", 460, 471, 14);
		Label(window, font, "Abbrechen", 665, 471, 14);
	}
	void DrawPlacementPreview(sf::RenderWindow& window, float left, float top)
	{
		// Draws a semi-transparent preview of the sprite that will be placed when clicking on the map
		if (browser.selected.empty() || mode != Mode::Place || (sheetDragging && sheetSelecting)) return;
		const sf::Vector2i pixel = sf::Mouse::getPosition(window);
		const sf::Vector2f mouse = EditorPosition(window, pixel);
		if (!IsMapArea(mouse) || IsOverObjectPanel(mouse)) return;
		sf::Vector2f position = WorldPosition(window, pixel);
		if (newType == MapObjectType::Scenery || newType == MapObjectType::Ground)
		{
			position.x = SnapToGrid(position.x, 64.0f);
			position.y = SnapToGrid(position.y, 64.0f);
		}
		if (sf::Texture* texture = GetCachedTexture(browser.selected))
		{
			sf::Vector2u size = texture->getSize();
			sf::Sprite sprite(*texture);
			float animationScale = 1.0f;
			if (brushTile)
			{
				ForEachBrushTile([&](const sf::IntRect& tile, sf::Vector2f offset)
				{
					sprite.setTextureRect(tile);
					sprite.setOrigin({ tile.size.x * 0.5f, tile.size.y * 0.5f });
					sprite.setScale({ 64.0f / tile.size.x, 64.0f / tile.size.y });
					sprite.setColor(sf::Color(255, 255, 255, 150));
					sprite.setPosition({ position.x + offset.x - left, position.y + offset.y - top });
					window.draw(sprite);
				});
				return;
			}
			else
			{
				MapObject preview{ "", newType, position.x, position.y, browser.selected };
				if (const SpriteAnimation* animation = GetNpcAnimation(preview, *texture))
				{
					const sf::IntRect frame = GetNpcFrame(*animation, 0.0);
					sprite.setTextureRect(frame);
					size = { static_cast<unsigned>(frame.size.x), static_cast<unsigned>(frame.size.y) };
					animationScale = animation->scale;
				}
			}
			if (size.x == 0u || size.y == 0u) return;
			sprite.setOrigin({ size.x * 0.5f, size.y * 0.5f });
			sprite.setScale({ animationScale * 64.0f / size.x, animationScale * 64.0f / size.y });
			sprite.setColor(sf::Color(255, 255, 255, 150));
			sprite.setPosition({ position.x - left, position.y - top });
			window.draw(sprite);
		}
	}
	void Draw(sf::RenderWindow& window, const sf::Font& font)
	{
		// Renders the complete editor window including map, UI panels, ribbons, and tooltips
		window.clear(sf::Color(22, 34, 26));
		window.setView(MapView(window));
		Viewport viewport{ static_cast<int>(MapWidth / zoom), static_cast<int>(MapHeight / zoom) };
		GameState preview;
		preview.activeMap = pickingTarget ? targetMap : document.map;
		preview.player.x = camera.x; preview.player.y = camera.y;
		RenderDefaultGround(window, viewport, preview);
		RenderMapObjects(window, viewport, preview);
		RenderTriggerDebug(window, viewport, preview);
		sf::VertexArray grid(sf::PrimitiveType::Lines);
		const float left = camera.x - viewport.width * 0.5f, top = camera.y - viewport.height * 0.5f;
		const sf::Color gridColor(255, 255, 255, 45);
		for (float x = std::ceil(left / 64) * 64; x < left + viewport.width; x += 64)
		{ const float px = x - left; grid.append(sf::Vertex({ px, 0 }, gridColor)); grid.append(sf::Vertex({ px, static_cast<float>(viewport.height) }, gridColor)); }
		for (float y = std::ceil(top / 64) * 64; y < top + viewport.height; y += 64)
		{ const float py = y - top; grid.append(sf::Vertex({ 0, py }, gridColor)); grid.append(sf::Vertex({ static_cast<float>(viewport.width), py }, gridColor)); }
		window.draw(grid);
		if (!pickingTarget && mode == Mode::Walls)
		{
			sf::VertexArray quarterGrid(sf::PrimitiveType::Lines);
			const sf::Color quarterColor(255, 255, 255, 25);
			for (float x = std::ceil(left / WallCellSize) * WallCellSize; x < left + viewport.width; x += WallCellSize)
			{ const float px = x - left; quarterGrid.append(sf::Vertex({ px, 0 }, quarterColor)); quarterGrid.append(sf::Vertex({ px, static_cast<float>(viewport.height) }, quarterColor)); }
			for (float y = std::ceil(top / WallCellSize) * WallCellSize; y < top + viewport.height; y += WallCellSize)
			{ const float py = y - top; quarterGrid.append(sf::Vertex({ 0, py }, quarterColor)); quarterGrid.append(sf::Vertex({ static_cast<float>(viewport.width), py }, quarterColor)); }
			window.draw(quarterGrid);
		}
		{
			sf::RectangleShape cell({ WallCellSize, WallCellSize });
			cell.setFillColor(sf::Color(220, 75, 55, 80));
			cell.setOutlineColor(sf::Color(255, 110, 75, 180));
			cell.setOutlineThickness(-1.0f / zoom);
			for (const WalkingCell& position : preview.activeMap.wallCells)
			{
				cell.setPosition({ position.x * WallCellSize - left, position.y * WallCellSize - top });
				window.draw(cell);
			}
		}
		if (!pickingTarget && mode == Mode::Select && selectedObject < document.map.objects.size() &&
			document.map.objects[selectedObject].type == MapObjectType::Npc)
		{
			sf::RectangleShape cell({ 64.0f, 64.0f });
			cell.setFillColor(sf::Color(30, 180, 230, 80));
			cell.setOutlineColor(sf::Color(70, 210, 250, 180));
			cell.setOutlineThickness(-1.0f / zoom);
			for (const WalkingCell& position : document.map.objects[selectedObject].walkingCells)
			{
				cell.setPosition({ position.x * 64.0f - left, position.y * 64.0f - top });
				window.draw(cell);
			}
		}
		sf::CircleShape marker(8.0f / zoom);
		marker.setOrigin({ 8.0f / zoom, 8.0f / zoom });
		const sf::Vector2f markerPosition = pickingTarget ? sf::Vector2f{ document.map.triggers[selectedTrigger].spawnX, document.map.triggers[selectedTrigger].spawnY } : spawn;
		marker.setPosition({ markerPosition.x - left, markerPosition.y - top });
		marker.setFillColor(sf::Color::Cyan);
		window.draw(marker);
		if (!pickingTarget && mode == Mode::Select && selectedObject < document.map.objects.size())
		{
			const auto& item = document.map.objects[selectedObject];
			sf::RectangleShape selection({ 64, 64 });
			selection.setOrigin({ 32, 32 });
			selection.setPosition({ item.x - left, item.y - top });
			selection.setFillColor(sf::Color::Transparent);
			selection.setOutlineColor(sf::Color::Yellow);
			selection.setOutlineThickness(2.0f / zoom);
			window.draw(selection);
		}
		if (!pickingTarget && TriggerPanelVisible())
		{
			const auto& trigger = document.map.triggers[selectedTrigger];
			sf::RectangleShape selection({ trigger.width, trigger.height });
			selection.setPosition({ trigger.x - left, trigger.y - top });
			selection.setFillColor(sf::Color::Transparent);
			selection.setOutlineColor(sf::Color::Cyan);
			selection.setOutlineThickness(2.0f / zoom);
			window.draw(selection);
			const float handleSize = 8.0f / zoom;
			sf::RectangleShape handle({ handleSize, handleSize });
			handle.setOrigin({ handleSize / 2.0f, handleSize / 2.0f });
			handle.setFillColor(sf::Color::Cyan);
			for (int row = 0; row < 3; ++row)
				for (int column = 0; column < 3; ++column)
				{
					if (row == 1 && column == 1) continue;
					handle.setPosition({ trigger.x - left + trigger.width * column / 2.0f, trigger.y - top + trigger.height * row / 2.0f });
					window.draw(handle);
				}
		}
		if (!pickingTarget) DrawPlacementPreview(window, left, top);
		window.setView(EditorView(window));
		FillRect(window, { { 0, MapTop }, { BrowserWidth, MapHeight } }, sf::Color(40, 43, 48));
		FillRect(window, { { 0, StatusTop }, { EditorWidth, EditorHeight - StatusTop } }, sf::Color(35, 38, 45));
		DrawRibbon(window, font);
		if (pickingTarget)
		{
			Label(window, font, "VORSCHAU", 10, MapTop + 10);
			Label(window, font, "Die Zielkarte wird nicht bearbeitet.", 10, MapTop + 36, 13);
			window.setTitle(L"Map-Editor - Zielposition wählen");
			window.display();
			return;
		}
		Label(window, font, "SPRITES (Mausrad)", 8, MapTop + 9);
		for (int row = 0; row < BrowserRows && browser.offset + row < static_cast<int>(browser.visible.size()); ++row)
		{
			const auto& entry = browser.visible[static_cast<std::size_t>(browser.offset + row)];
			const float y = static_cast<float>(BrowserFirstRow + row * BrowserRowHeight);
			const float indent = static_cast<float>((std::min)(entry.depth, 6) * 16);
			if (!entry.folder && entry.path == browser.selected)
				FillRect(window, { { 0, y }, { BrowserWidth - 2, BrowserRowHeight - 1 } }, sf::Color(53, 79, 111));
			if (!entry.folder)
			{
				if (sf::Texture* texture = GetCachedTexture(entry.path))
				{
					sf::Sprite sprite(*texture);
					auto size = texture->getSize();
					if (std::filesystem::path(entry.path).parent_path().generic_string() == "Assets/Sprites/Characters")
					{
						MapObject preview{ "", MapObjectType::Npc, 0.0f, 0.0f, entry.path };
						if (const SpriteAnimation* animation = GetNpcAnimation(preview, *texture))
						{
							const sf::IntRect frame = GetNpcFrame(*animation, 0.0);
							sprite.setTextureRect(frame);
							size = { static_cast<unsigned>(frame.size.x), static_cast<unsigned>(frame.size.y) };
						}
					}
					if (size.x && size.y) sprite.setScale({ 30.0f / size.x, 30.0f / size.y });
					sprite.setPosition({ 3 + indent, y + 2 }); window.draw(sprite);
				}
			}
			const std::string label = entry.folder ? std::string(browser.IsExpanded(entry.path) ? "[-] " : "[+] ") + entry.label : entry.label;
			sf::String name = sf::String::fromUtf8(label.begin(), label.end());
			const std::size_t limit = static_cast<std::size_t>(22 - (std::min)(entry.depth, 6) * 2);
			if (name.getSize() > limit) name = name.substring(0, limit - 3) + "...";
			const auto utf8 = name.toUtf8();
			Label(window, font, std::string(utf8.begin(), utf8.end()), (entry.folder ? 8.0f : 38.0f) + indent, y + 7, 12);
		}
		DrawTriggerPanel(window, font);
		DrawObjectPanel(window, font);
		DrawMapPropertiesPanel(window, font);
		DrawRenameTriggerDialogue(window, font);
		const sf::Color statusText(211, 222, 236);
		Label(window, font, "Wetter: " + document.map.defaultWeather, 10, StatusTop + 6, 12, statusText);
		if (TriggerPanelVisible())
		{
			const auto& trigger = document.map.triggers[selectedTrigger];
			Label(window, font, "Zonengröße: " + std::to_string(static_cast<int>(trigger.width)) + " x " + std::to_string(static_cast<int>(trigger.height)), BrowserWidth + 10, StatusTop + 6, 12, statusText);
		}
		else if (mode == Mode::Select && selectedObject < document.map.objects.size())
		{
			const auto& object = document.map.objects[selectedObject];
			Label(window, font, "Objektposition: " + std::to_string(static_cast<int>(object.x)) + ", " + std::to_string(static_cast<int>(object.y)), BrowserWidth + 10, StatusTop + 6, 12, statusText);
		}
		Label(window, font, "WASD / Pfeile / Mitteltaste: Ansicht bewegen    |    Mausrad: Zoom", 805, StatusTop + 6, 12, statusText);
		if (window.hasFocus())
		{
			const sf::Vector2f mousePosition = EditorPosition(window, sf::Mouse::getPosition(window));
			const std::string tooltip = TooltipAt(mousePosition);
			if (!tooltip.empty()) DrawTooltip(window, font, mousePosition, tooltip);
		}
		std::wstring title = document.path.empty() ? L"Keine Karte" : document.path.filename().wstring();
		if (document.dirty) title += L" *";
		window.setTitle(L"Map-Editor - " + title + L" | Spielordner: " + root.wstring());
		window.display();
	}
};
#endif
