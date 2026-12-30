# MyRPG – eigene kleine RPG-Engine

MyRPG ist ein Windows-Projekt, in dem ich meine eigene kleine RPG-Engine mit C++20 und SFML 3 entwickle. Der aktuelle Stand ist ein spielbarer Prototyp mit Bewegung, Karten, Animationen, Kollisionen, NPCs, Dialogues, Nahkampf, Sprint und Effekten.

# Wie dieses Projekt entstanden ist

Nach Experimenten mit verschiedenen Programmiersprachen entstand die Idee eines kleinen Spiels, das sich durch eigene Assets und Skripte erweitern lässt. Ein erster Versuch im Browser wurde wegen Schwierigkeiten beim Lesen von Assets in Unterordnern abgebrochen. Die aktuelle Version entstand mit Visual Studio und SFML und wird weiterentwickelt.

> Diese 2D-Engine soll später auch ohne Programmierkenntnisse das Erstellen eines eigenen kleinen Adventures ermöglichen. Durch eigene Assets, Skripte und Karten soll man seine Welt erschaffen können, ohne den Quellcode zu verändern.
> Der Prototyp enthält einen einfachen Map-Editor und datengetriebene Trigger-Ereignisse, aber noch keine Skript-Laufzeit.

## 📚 Dokumentation

Das [DesignDocument.md](./DesignDocument.md) beschreibt die technische Architektur, Spielsysteme, Daten- und Asset-Formate sowie die offenen Entwicklungsfragen.

## 📸 Screenshots

![MyRPG Screenshot der überarbeiteten Town1-Karte vom 04.12.2026](Assets/screenshots/Town1-2026-12-04.png)

![MyRPG Screenshot vom 27.11.2026, 18:57](Assets/screenshots/Screenshot%202026-11-27%20185744.png)

![MyRPG Screenshot vom 27.11.2026, 18:57](Assets/screenshots/Screenshot%202026-11-27%20200303.png)

## ✨ Aktueller Funktionsumfang

- **Hauptmenü** mit Titelbild, `Spiel laden`, `Neues Spiel`, `Einstellungen` und `Spiel beenden`; Bedienung mit Hoch/Runter und Enter/Leertaste oder per Maus.
- **Spielstände:** Unter `Neues Spiel` einen Spielnamen eingeben und mit `Spiel starten` oder Enter bestätigen. Erst dann wird ein eigener Stand mit der Startposition angelegt. Unter `Spiel laden` lässt sich der benannte Stand auswählen, laden oder nach Bestätigung löschen. Bei einem NPC mit aktivierter `Savepoint`-Option (z. B. Karl Nickel) nach der Begrüßung die Übernachtung mit `Ja` bestätigen. Pfeiltasten und Enter/Leertaste/E oder Mausklick wählen die Antwort; Esc bricht ab. In der anschließenden Spielstandliste überschreibt Enter/Leertaste nach einer Warnung den ausgewählten Stand, `N` öffnet die Namenseingabe für einen neuen Stand, `L` lädt nach einer Warnung ohne vorheriges Speichern und `Entf` löscht nach Bestätigung. Auch Maus und `Esc`/`Zurück` sind nutzbar. Neue Stände erhalten den eingegebenen Namen, überschriebene den Namen des laufenden Spiels; beide übernehmen dessen Spielzeit, Karte und Position. Die Spielstandlisten zeigen die Spielzeit als Stunden:Minuten:Sekunden; sie zählt nur während der unpausierten Spielzeit. Bei älteren Ständen ist die bisherige Dauer unbekannt; nach dem Laden wird nur die seitdem erfasste Dauer angezeigt. Nach erfolgreichem Speichern wird es kurz dunkel und wieder hell. Beim Schließen oder bei Rückkehr zum Hauptmenü warnt das Spiel vor ungespeichertem Fortschritt und speichert nicht. Neue Stände liegen unter `%LOCALAPPDATA%\MyRPG\Saves`; die bisherige `savegame.json` erscheint als `Bisheriger Spielstand`.
- **Spielschleife** mit Delta-Time-basierter Bewegung und standardmäßig unbegrenzter Bildrate
- **Sound:** Eigenständige, stilisierte 16-Bit-RPG-Sounds orientieren sich an der SNES-Ära, ohne Originalsamples zu übernehmen. Menü- und Dialogue-Eingaben, NPC-Interaktionen und der Magie-Testeffekt teilen einen Klickton; derselbe Angriffseffekt ertönt beim Start eines Spielerschlags mit leichter Tonhöhenvariation und bei einem Gegnerschlag erst beim tatsächlichen Treffer. Die leise Schrittaufnahme wird beim Laufen durchgehend wiederholt und beim Sprinten schneller abgespielt; im Stillstand, in Menüs und Dialogues stoppt sie. Beim Aufheben von Münzen ertönt ein eigener Klang. Die Assets liegen unter `Assets/Sounds/` (UI, Combat, Movement, Items) und werden mit dem Build kopiert.
- **Steuerung** mit WASD oder Pfeiltasten; diagonale Bewegung wird normalisiert. Die linke oder rechte Umschalttaste sprintet bei gleichzeitiger Bewegung. `Leertaste` löst außerhalb von Menüs und Dialogues einen Schlag aus, `E` spricht NPCs an oder hebt gelandetes Loot auf, `F` öffnet das pausierende Zauberrad, `I` öffnet das Inventar und `Esc` öffnet das Pausenmenü. Im Zauberrad wählen `A`/`D` einen Effekt und `E` öffnet die Zielauswahl. Blau markiert den Spieler, Rot einen sichtbaren Gegner; `A`/`D` wechseln Gegner, `E` startet den Effekt und `F`/`Esc` gehen zurück.
- **Controller-Support:** Die Steuerung ist standardmäßig ausgeschaltet; nach dem Aktivieren verwendet SFMLs herstellerunabhängige Joystick-Schnittstelle automatisch das erste verbundene Gerät, sofern keines ausgewählt wurde. Über `Einstellungen → Controller-Einstellungen` lassen sich Gerät und Belegung anpassen. Die Geräteauswahl wird anhand von Hersteller-ID, Produkt-ID, Gerätename und Reihenfolge gespeichert und beim erneuten Verbinden wieder gefunden; fehlt das gewählte Gerät, zeigt das Menü dies an. X/Y und falls vorhanden das Steuerkreuz bewegen die Figur und navigieren Menüs mit 50 % Totzone. Die vier Richtungen lassen sich per Taste oder Stick-/Steuerkreuzachse belegen; Sprint, Schlag, Interaktion/Bestätigen, Magie, Pause, Inventar und die Spielstandaktionen Löschen, Neu und Laden per Taste. Eine neu vergebene Taste bzw. Achsrichtung entfernt eine vorherige Zuweisung, Esc bricht ab. Die Belegung funktioniert auch bei ausgeschaltetem Controller; Spielernamen benötigen weiterhin Tastatureingabe.
- **Sprint und Ausdauer:** Die Ausdauer beträgt 100 Punkte und sinkt beim tatsächlichen Sprinten um 27 Punkte pro Sekunde; ohne Sprinten regeneriert sie um 36 Punkte pro Sekunde. Wird sie beim Sprinten vollständig verbraucht, bleibt sie beim Weitergehen auf null, bis der Spieler stehenbleibt; bei leerer Ausdauer ist Sprinten bis zum Loslassen der Umschalttaste gesperrt. Jeder gestartete Schlag verbraucht die gesamte Ausdauer; während der Schlaganimation regeneriert sie nicht. Der Angriffsschaden skaliert mit der verbleibenden Ausdauer (bei ≤ 10 % kein Schaden).
- **Schlag / Nahkampf:** Leertaste löst eine einmalige Schlaganimation in Blickrichtung aus. Während des Schlags bleiben Bewegung und Richtung gesperrt; diagonale Blickrichtungen verwenden wie im Stillstand die linke bzw. rechte Richtung und erneutes Drücken wird ignoriert. Der Schlag verursacht einmalig ausdauerabhängigen Schaden (Basisschaden 10) an als Gegner markierten NPCs im Nahkampfbereich vor dem Spieler. Treffer zeigen Schadenszahlen und ein kurzes helles Aufblitzen, unterbrechen Angriffe und sperren diese für 0,5 Sekunden. Bei voller Ausdauer zu Schlagbeginn rutscht der Gegner bis zu ein Kartenfeld zurück, sofern kein Hindernis im Weg steht. Vorhandene `hit`-Posen erscheinen bei positivem Schaden; die Trefferlogik ist auch im Release aktiv, protokolliert wird nur im Debug-Build.
- **NPC-Gegner:** Normale NPCs haben standardmäßig 100 HP; Gegner haben 10 HP pro Level (derzeit Level 1). Im Editor kann über `HP` ein eigener positiver Wert gesetzt oder durch eine leere Eingabe wieder entfernt werden; bestehende `health=`-Angaben bleiben als Override erhalten. Die Checkbox `Enemy` legt fest, ob der Charakter schlagbar ist. `Passiv` (greift nicht an) und `Unendlich leben` sind unabhängig davon wählbar. Bei Entdeckung im Sichtkegel bleibt ein aktiver Gegner eine Sekunde stehen und zeigt ein Ausrufezeichen. Verlässt der Spieler währenddessen den Erkennungsbereich oder verschwindet hinter einer Wand, endet die Warnung ohne Aggro. Im Nahbereich beginnt die Aggro dagegen sofort, auch während der Warnung. Nach erfolgreicher Erkennung verfolgt er den Spieler mindestens zehn Sekunden lang und anschließend weiter, solange er sichtbar bleibt. Danach kehrt er entlang seines Hinwegs zur Walking Area zurück. Besiegte NPCs werden nicht mehr gezeichnet, bewegt, angesprochen oder als Hindernis berücksichtigt. Der `TrainingDummy1` ist ein stationäres Trainingsziel mit unendlichem Leben und voreingestellter Gegner-Option; auf Town1 steht ein Exemplar. NPC-HP werden noch nicht im Spielstand gespeichert und beim Kartenladen zurückgesetzt.
- **Spielerleben und Treffer:** Der Spieler hat 50 HP, angezeigt über der Ausdauerleiste: Die Gesundheitsleiste ist ab 50 % grün, darunter gelb und unter 20 % rot mit langsamem, weichem Blinken. Aktive Gegner verursachen pro Treffer 10 Schaden; normalerweise blockt der Spieler mit 10 % Wahrscheinlichkeit und reduziert den Schaden um 5 bis mindestens 0. Über dem Spieler erscheint dann der tatsächlich abgezogene Schaden, neben der Lebensleiste kurz `Blocked` mit dem absorbierten Wert. Rote Schadenszahlen über Spielern und Gegnern springen mehrmals wie ein Ball zufällig nach links oder rechts und werden mit steigendem Schadenswert bis 1000 größer. Bei einem Spielerschlag mit voller Ausdauer ist die Zahl zusätzlich 30 % größer und springt länger. Der Spieler blitzt bei jedem Treffer kurz hell auf, auch beim Blocken und während eines Angriffs. Die richtungsabhängige Treffer- oder Blockpose dauert 0,25 Sekunden; Bewegung und Angriff bleiben möglich, laufende Angriffe haben bei der Animation Vorrang. Der Treffer selbst verschiebt den Spieler nicht. Bei 0 HP bleibt das Spiel vorerst spielbar. Erfolgreiches Speichern bei einem NPC heilt vollständig und speichert die vollen HP; ältere Stände ohne HP laden mit 50.
- **Pausenmenü** mit `Esc` öffnen und schließen; es bietet `Spiel laden`, `Einstellungen` und `Zum Hauptmenü`. Einstellungen öffnen ein separates Untermenü und führen zurück zum Pausenmenü. `Zum Hauptmenü` fragt vor dem Verwerfen ungespeicherten Fortschritts. **Einstellungen** lassen sich auch direkt im Hauptmenü öffnen. Hoch/Runter wählt VSync, das FPS-Limit (60, 120, 200 oder unbegrenzt), die FPS-Anzeige oder `Controller-Einstellungen`; Links/Rechts, Enter, Leertaste oder ein Linksklick ändern den Wert. Ein Klick schaltet das FPS-Limit zum nächsten Wert weiter. Bei VSync an ist das Limit ausgegraut und nicht auswählbar; der Wert bleibt für VSync aus erhalten. Die FPS-Anzeige ist auch im Release verfügbar. Änderungen werden in `%LOCALAPPDATA%\MyRPG\settings.json` gespeichert und beim Start geladen.
- **Loot:** Besiegte endliche Gegner hinterlassen mit 30 % Wahrscheinlichkeit Loot: derzeit Münzen oder einen animierten Loot-Beutel. Nach der Landung hebt `E` das nächste Münz-Loot oder den Beutel vor dem Spieler auf; NPCs haben bei gleichem Abstand Vorrang. Jeder Beutel enthält vorerst einen Testtrank. Im Inventar (`I`) erscheinen Itemliste, Anzahl, Bild, Beschreibung und Eigenschaften; verwendbar sind Items noch nicht. Münzen und Items werden am Speicherpunkt gespeichert; nicht eingesammeltes Loot verschwindet beim Kartenwechsel oder Laden.
- **2D-Rendering** mit Spielerfigur, gekacheltem Kartenboden und Kartenobjekten. Umgebungstexturen werden bilinear gefiltert; Tilesheet-Ausschnitte werden getrennt gecacht, damit keine benachbarten Tiles hineinfiltern. Figuren bleiben ungefiltert.
- **Kollisionen** mit soliden Kartenobjekten, NPCs, Loot und separat gesetzten Wandfeldern. Nur im Debug-Build zeigen Konturen die Spieler- und NPC-Hitboxen. In `src\engine\GameTypes.h` legt `Player::hitboxSize` die Seitenlänge fest; ein positiver `Player::hitboxOffsetY` verschiebt die Hitbox nach unten, ohne das Sprite zu verschieben.
- **Karten** aus Textdateien im `.map`-Format; Town1 ist die Startkarte und über den südlichen Pfad mit dem Nordeingang von `forest1` verbunden. Dort befindet sich ein aktiver Testgegner. Die Waldkarte verwendet das kompakt angeordnete Spritesheet `Forest1.png`.
- **Trigger** für Magieeffekte, Wetterwechsel, Screen Shake, Monologe und dynamische Kartenwechsel.
- **Kartenwechsel** mit Fade-out/Fade-in und pro Trigger festlegbarer Spawn-Position
- **NPCs**: NPCs können als `npc`-Objekte in Karten platziert, benannt und mit eigenen Laufanimationen versehen werden. Optional bewegen sie sich innerhalb einer im Map-Editor markierten Walking Area; solide NPCs blockieren den Spieler und andere NPCs.
- **NPC-Dialogues**: `E` spricht den nächsten NPC im Blickfeld an. Linksklick, `E`, Enter oder Leertaste zeigen den nächsten Absatz; `Esc` beendet den Dialogue. Namensgleiche UTF-8-JSON-Dateien in `Assets/Dialogues/` enthalten ein `greeting`-Array mit den Textabsätzen, beispielsweise `Karl Nickel.json`. Ohne Datei erscheint `...`; fehlerhafte Dateien werden gemeldet. Details stehen im Design-Dokument.
- **Spieler- und NPC-Animationen**: Der Spieler verwendet Laufanimationen in acht Richtungen sowie Stillstands- und Angriffsanimationen in vier Richtungen aus `.anim`-Dateien. Diagonale Blickrichtungen verwenden im Stillstand die linke bzw. rechte Animation. NPCs können Richtungsanimationen oder eine statische Pose und zusätzlich einen `hit`-Clip besitzen.
- **Magieeffekte**: sechs automatisch erkannte GPU-Shader-Effekte (Sparkle, Fire, Lightning, Frost, Vortex und Heal) in `Assets/Shaders/Effects/`. `F` öffnet das animierte Zauberrad. Feuer verursacht 5 Schaden und anschließend fünf Sekunden lang 1 Schaden pro Sekunde; erneutes Wirken startet die Brenndauer neu. Blitz trifft das Ziel und den nächsten Gegner innerhalb von fünf Metern mit je 5 Schaden. Frost verursacht 5 Schaden und friert den Gegner für drei Sekunden in einem animierten Eisblock ein. Wirbel trifft das Ziel mit 5 Schaden und weitere Gegner innerhalb von drei Metern mit je 2 Schaden; alle werden in dieselbe Richtung weggestoßen und erholen sich eine halbe Sekunde. Heilung stellt bis zu 10 Lebenspunkte wieder her und pausiert die Spielwelt für eine Sekunde, während die Heilungsanimation läuft. Funkeln erhöht die Blockchance für zehn Sekunden auf 90 % und lässt den Spieler währenddessen blau glühen. Die Icons liegen unter `Assets/Shaders/Effects/Icons/`.
- **Screen Shake**: Ein eigenständiges Trigger-Ereignis für Story-Zwecke erschüttert kurz die Spielwelt; es ist kein Zauber. Die Testzone liegt auf Town1 bei x=1248, y=672; Lightning und konfigurierbare Magieeffekte können den Shake zusätzlich auslösen.
- **Wetter**: Regen, Nebel, Hitze und Schnee als Shader-Effekte in `Assets/Shaders/Weather/`; das Standardwetter ist pro Karte festlegbar und kann über Trigger geändert oder ausgeschaltet werden. Auf Town1 liegen fünf Wetter-Testzonen.
- **Textur-Cache** zur Wiederverwendung geladener Texturen
- **Kamera und Letterbox-Viewport** mit einer Basisauflösung von 1280 × 960 (4:3); das Seitenverhältnis bleibt beim Ändern der Fenstergröße erhalten
- **Debug-Anzeigen** für Karten-ID, Position, letztes Ereignis, Raster, Triggerbereiche, Hitboxen und gegnerische Sichtbereiche nur im Debug-Build. Im Release-Build bleiben diese Anzeigen verborgen; die Spielfunktionen selbst bleiben aktiv.
- **Map-Editor**: Im Debug-Build öffnet `F2` während des Spiels ein separates Fenster und pausiert das Spiel. Im Release-Build bleibt die gespeicherte Freigabe erforderlich; der Aktivierungsbutton ist ausgeblendet. Nicht während eines Kartenübergangs verfügbar.

### Map-Editor

Im Release-Build ist der Editor standardmäßig ausgeschaltet und kann nicht mehr im Einstellungsmenü aktiviert werden. Eine bereits gespeicherte Freigabe bleibt erhalten: Ist `map_editor_enabled` in der Einstellungsdatei `true`, öffnet `F2` den Editor. Im Debug-Build ist `F2` ohne Aktivierung verfügbar. Für einen finalen Build lässt sich der Editor samt Release-Einstellung ausschließen, indem `MYRPG_MAP_EDITOR_ENABLED` in `src/BuildConfig.h` auf `0` gesetzt wird (alternativ als Compilerdefinition). Die Debug-Anzeigen im Spielfenster bleiben unabhängig davon auf Debug beschränkt.

Das Editorfenster lässt sich in der Größe ändern. Die feste Arbeitsfläche von 1280×800 (16:10) behält wie das Spielfenster ihr Seitenverhältnis durch zentriertes Letterboxing; Layout, Karte und Mausbedienung passen sich gemeinsam an.

Oben bündelt ein Menüband **Datei**, **Karte**, **Bearbeitungsmodus** und **Werkzeuge**. Der aktive Modus ist blau markiert. Direkt darunter steht die Bedienhilfe; beim Überfahren einer Schaltfläche erklärt sie deren Funktion. Links ist der Sprite-Browser, rechts stehen die zum Modus und zur Auswahl passenden Eigenschaften.

Unter **Datei** erstellen oder öffnen `Neu` und `Oeffnen` Karten in `Assets/Maps` neben der EXE. `Neu` verwendet den Dateinamen als Karten-ID; Namen dürfen Buchstaben, Ziffern, `_` und `-` enthalten. Unter **Karte → Eigenschaften** lassen sich Standardboden und Standardwetter festlegen. Für den Boden ein Sprite auswählen und optional in der Sheet-Ansicht ein einzelnes Tile anklicken; anschließend `Auswahl als Boden setzen` drücken. Ohne Tile wird das ganze Sprite verwendet; eine Mehrfachauswahl ist als Standardboden nicht zulässig. Das Wetter wird aus der scrollbaren Liste gewählt. Neue Karten benötigen vor dem Speichern einen Boden.

- **Platzieren:** Ein Sprite im Browser wählen und auf die Karte klicken oder ziehen, um ein oder mehrere Exemplare zu setzen. Die Sprite-Auswahl aktiviert den Modus automatisch. Links lassen sich Ordner anklicken und mit dem Mausrad scrollen; `Environment` und seine Unterordner sind zunächst geöffnet. `Characters` erscheint als Kategorie `NPCs` mit `NPC_`-Sprites und `TrainingDummy1`; andere Charakter-Sprites wie `enemy_bandit_1` werden derzeit nicht im Browser angeboten. Unter **Werkzeuge → Sheet-Ansicht (G)** wählt ein Klick ein Tile; mit `Umschalt` und Ziehen wird ein rechteckiger Bereich von bis zu 4096 Tiles ausgewählt. Anschließend auf die Karte klicken oder die Auswahl aus dem Sheet auf die Karte ziehen. Der Mauszeiger bestimmt die Position des linken oberen Tiles; die Zellen werden einzeln mit je 64 × 64 Welteinheiten und der aktuellen Solid- und Typvorgabe platziert. Mehrfachauswahlen werden pro Klick einmal gesetzt und lassen sich danach einzeln bearbeiten. Ohne gewähltes Tile wird das ganze Sprite platziert.

- **Sheet-Ansicht (G):** Öffnet als eigener, verschiebbarer Fenster das gewählte Sprite in Rasteransicht. Die Rasterzelle ist standardmäßig 16 px, per -/+ und Voreinstellungen (8, 16, 32, 64, 128) einstellbar, und wird auf 64 px Spielgröße skaliert. Ein Klick wählt das Tile als Pinsel; `Umschalt` und Ziehen markiert einen rechteckigen Bereich. Im Sheet-Fenster verschieben WASD/Pfeiltasten und die mittlere Maustaste die Ansicht, das Mausrad zoomt um den Mauszeiger. Ein Klick auf die Karte platziert, Ziehen aus dem Sheet-Fenster auf die Karte setzt die Auswahl; der Mauszeiger verankert das linke obere Tile. Ein Sprite ohne gewähltes Tile wird als vollständiges Bild behandelt.

- **Auswählen (`Tab`):** Objekte anklicken und ziehen. Rechts schaltet `Solid aktivieren` die Kollision für das ausgewählte Objekt ein oder aus; im Platziermodus gilt die Checkbox als Vorgabe für neue Objekte. `Objekttyp` ändert den Typ des ausgewählten Objekts oder die Vorgabe für neue Objekte. Bei ausgewählten NPCs können der Anzeigename bearbeitet, die `Walking Area` über `Flaeche bearbeiten` auf dem Raster ein- oder ausmarkiert und über `Dialoguedatei erstellen / bearbeiten` die zugehörige `Assets/Dialogues/<Anzeigename>.json` geöffnet oder als Datei mit einem `greeting`-Array erstellt werden. Ein NPC muss dafür einen gültigen Anzeigenamen haben; gleiche Anzeigenamen teilen sich dieselbe Dialoguedatei. Unter den NPC-Options stehen `Unendlich leben`, `Passiv (greift nicht an)` und `Enemy` als unabhängig voneinander schaltbare Flags sowie `Savepoint`. Beim Platzieren eines `TrainingDummy1` sind `Unendlich leben`, `Passiv` und `Enemy` standardmäßig aktiv. `Entf` entfernt das ausgewählte Objekt oder in diesen beiden Modi ohne Auswahl das oberste Objekt unter dem Mauszeiger; darunter liegende Objekte oder der Standardboden werden wieder sichtbar. Erneutes `Tab` wechselt zurück zu **Platzieren**.

- **Trigger (`T`):** Auf einer freien Stelle ziehen legt eine rechteckige Zone an; ein einfacher Klick erzeugt eine 64 × 64 große Zone. Ziehen im Inneren verschiebt die Zone. Ziehen an den Seiten oder Ecken der ausgewählten Zone ändert ihre Größe; die gegenüberliegende Seite bleibt fest und die Mindestgröße beträgt eine Welteinheit pro Richtung. Mit `Umschalt` lässt sich die Zone auch am Rand verschieben. `Entf` löscht sie, erneutes `T` wechselt zurück zu **Platzieren**.

- **Wand (`B`):** Klick oder Ziehen markiert bzw. entfernt unsichtbare, 32 × 32 Welteinheiten große Wandfelder unabhängig von Sprites. Das erste Feld eines Pinselstrichs bestimmt, ob Felder hinzugefügt oder entfernt werden. Sie blockieren Spieler und NPCs auch im Release und verdecken die Sicht aktiver Gegner.

- **Startpunkt (`P`):** Ein Klick auf die Karte setzt die Spielerposition für `Im Spiel uebernehmen` und kehrt zum vorherigen Modus zurück. `Esc` bricht die Auswahl ab, ohne den Startpunkt zu ändern.

Für die ausgewählte Triggerzone stehen rechts **Kartenwechsel**, **Effekte**, **Wetter** und **Dialogue (Monologue)** sowie `Glow aktivieren` bereit. Ein Trigger hat höchstens ein Ereignis; `Kein Ereignis` in einer der Listen entfernt die bisherige Zuordnung. Glow verändert nur die Darstellung und ist auch im Release sichtbar. Neue Zonen beginnen mit `screen_shake` und ohne Glow. Bei einem Kartenwechsel öffnet `Zielposition auf Karte waehlen` eine nicht bearbeitbare Vorschau: Ein Klick setzt die Zielposition, `Esc` bricht ab. Ohne Angaben gilt `(0, 0)`.

**Dialogue (Monologue)** weist das Ereignis `dialogue` zu und fragt, ob `Assets\Dialogues\<Triggername>.json` erstellt bzw. bearbeitet werden soll. Eine neue Datei enthält bereits zwei Standardabsätze im `monologue`-Array; vorhandene Dateien werden nicht überschrieben. Windows öffnet sie in der Standard-App für `.json`. Über `Dialoguedatei erstellen / bearbeiten` kann die Datei später erneut geöffnet werden. Nach Umbenennen gilt der neue Triggername; die alte Datei bleibt erhalten. Die Dateien liegen neben der EXE und müssen wie fertige Karten manuell ins Projekt übernommen werden.

`WASD`, Pfeiltasten oder die mittlere Maustaste verschieben die Kartenansicht. Das Mausrad über der Karte zoomt.

`Speichern` schreibt nur in den Spielordner. `Im Spiel uebernehmen` aktiviert die gespeicherte Karte und setzt die Figur auf den gewählten Startpunkt; bei ungespeicherten Änderungen wird vorher nach dem Speichern gefragt. Vor Kollisionen und Triggern am Startpunkt wird gewarnt. Der Editor bleibt bis zum Schließen geöffnet und das Spiel pausiert. Ungespeicherte Änderungen können beim Schließen oder Kartenwechsel verworfen werden.

Vor dem ersten Überschreiben einer vorhandenen Karte wird eine unveränderliche Sicherung `<dateiname>.map.original.bak` daneben angelegt. Sie wird nie automatisch gelöscht oder ersetzt. Änderungen und Sicherungen liegen im Spielordner: Ein Build kann Karten überschreiben, und Bereinigen kann den Ausgabeordner entfernen. Fertige Karten und zusätzliche Sprites daher rechtzeitig manuell ins Projekt übernehmen oder anderweitig sichern. Bei eingebautem Editor ist der EXE-Ordner das Arbeitsverzeichnis, damit Spiel und Editor dieselben Assets verwenden. Der Spielordner muss zum Speichern beschreibbar sein.

## 🚀 Quick Start

### Voraussetzungen

- Windows x64 und Visual Studio 2026 mit der Workload **Desktopentwicklung mit C++** (MSVC v145 und Windows SDK).
- Git, eine Internetverbindung für den ersten Build und ein initialisiertes [vcpkg](https://github.com/microsoft/vcpkg). Das mit Visual Studio mitgelieferte vcpkg kann verwendet werden; eine globale vcpkg-Integration ist nicht nötig.

### Projekt starten

1. Öffne `MyRPG.slnx` in Visual Studio.
2. Wähle **Debug** und **x64**, baue über **Build → Build Solution** und starte das Programm.

Vor dem Kompilieren installiert der Build SFML 3, nlohmann-json und deren Abhängigkeiten aus dem Manifest automatisch für `x64-windows` in `vcpkg_installed/`. Der erste Build kann wegen Downloads und Kompilierung länger dauern. Bei späteren Builds prüft vcpkg die Abhängigkeiten erneut und übernimmt auch Änderungen am Manifest oder an der Registry-Konfiguration; bereits aktuelle Pakete werden nicht erneut installiert. `vcpkg_installed/` wird nicht versioniert.

Das Projekt sucht vcpkg zuerst unter `VCPKG_ROOT`, dann in der Visual-Studio-Installation und unter `%USERPROFILE%\vcpkg`; andernfalls muss `vcpkg.exe` im `PATH` liegen. Für MSBuild kann der Pfad zur ausführbaren Datei auch mit `/p:MyRPGVcpkgExe="C:\Pfad\zu\vcpkg.exe"` angegeben werden. Ist kein initialisiertes vcpkg vorhanden, kann es einmalig außerhalb des Projekts eingerichtet werden:

```powershell
git clone https://github.com/microsoft/vcpkg.git "$env:USERPROFILE\vcpkg"
& "$env:USERPROFILE\vcpkg\bootstrap-vcpkg.bat"
```

Schlägt die Installation fehl, zeigt die Build-Ausgabe den vcpkg-Fehler; prüfe insbesondere Internetverbindung, Git und den gewählten vcpkg-Pfad und starte den Build erneut. Das Projekt unterstützt ausschließlich Windows x64.

### So bindet das Projekt SFML ein

Die Abhängigkeiten sind im Manifest `vcpkg.json` deklariert; SFML muss nicht separat heruntergeladen oder manuell in den Visual-Studio-Projekteigenschaften eingetragen werden. Ein MSBuild-Schritt installiert das Manifest vor dem Kompilieren; die Projektdatei verwendet die installierten Dateien unter `vcpkg_installed/x64-windows/`:

- Header werden aus `include/` eingebunden, zum Beispiel mit `#include <SFML/Graphics.hpp>`.
- Im **Debug**-Build werden die Debug-Bibliotheken aus `debug/lib/` gelinkt (`sfml-graphics-d.lib`, `sfml-window-d.lib`, `sfml-system-d.lib` und `sfml-audio-d.lib`). Im **Release**-Build werden die entsprechenden Release-Bibliotheken aus `lib/` verwendet.
- Nach dem Build kopiert ein MSBuild-Schritt automatisch die passenden SFML-Laufzeit-DLLs aus `debug/bin/` (Debug) beziehungsweise `bin/` (Release) neben die ausführbare Datei. Die Game-Assets aus `Assets/` werden ins Ausgabeverzeichnis kopiert; `Assets/screenshots/` für dieses README ist davon ausgenommen.

Damit lässt sich das Programm direkt aus dem jeweiligen Build-Ausgabeverzeichnis starten. Für eine andere vcpkg-Architektur oder ein anderes Triplet müsste neben der Installation auch die derzeit auf `x64-windows` festgelegte Projektkonfiguration angepasst werden.

## 📁 Projektstruktur

```
MyRPG/
├── main.cpp                       # Win32-Einstiegspunkt, Spielschleife, Eingabe und Viewport
├── src/
│   ├── BuildConfig.h              # Freischaltung des Map-Editors
│   ├── engine/
│   │   ├── AnimationLoader.h      # Parser für .anim-Dateien
│   │   ├── LootDrops.h             # Loot-Zustand und Sammeln
│   │   ├── LootDropRenderer.h      # Loot zeichnen
│   │   ├── Combat.h               # Nahkampf und Schaden
│   │   ├── ControllerInput.h      # Joystick-Eingaben und Geräteauswahl
│   │   ├── DamageNumberRenderer.h # Schadenszahlen zeichnen
│   │   ├── DamageNumbers.h        # Zustand der schwebenden Schadenszahlen
│   │   ├── DialogueBox.h          # Dialoguefenster und Absatzsteuerung
│   │   ├── DialogueLoader.h       # JSON-Dialogues für NPCs und Trigger
│   │   ├── EnemyAI.h              # Erkennung, Verfolgung und Gegnerangriffe
│   │   ├── GameEngine.h           # Bewegung, Kollisionen, Trigger, Kartenwechsel und Ausdauer
│   │   ├── GameLoopSupport.h      # Delta-Time-Begrenzung und Letterboxing
│   │   ├── GameRenderer.h         # Rendering, Kamera und Textur-Cache
│   │   ├── GameTypes.h            # Spielzustand und Datenstrukturen
│   │   ├── MagicEffectRegistry.h  # Automatische Magie-Shader-Erkennung
│   │   ├── MagicEffects.h         # Zustand der laufenden Magieeffekte
│   │   ├── MagicRenderer.h        # Darstellung der Magieeffekte
│   │   ├── MainMenu.h             # Titelbildschirm und Hauptmenü
│   │   ├── MapLoader.h            # Parser für .map-Dateien
│   │   ├── MenuFont.h             # Gemeinsame Systemschrift für Menüs
│   │   ├── PauseMenu.h            # Pausenmenü
│   │   ├── SaveGameStore.h        # Mehrere benannte Spielstände
│   │   ├── SettingsMenu.h         # Einstellungsmenü, VSync und Controller-Einstellungen
│   │   ├── SettingsStore.h        # JSON-Einstellungen laden und speichern
│   │   ├── SoundEffects.h         # Klick-, Schlag-, Schritt- und Münzsounds
│   │   ├── UserDataFiles.h        # Gemeinsame Speicher-/Benutzerdaten-Hilfen
│   │   ├── Weather.h              # Wetterzustand und Shader-Erkennung
│   │   └── WeatherRenderer.h      # Wetter-Shader-Overlay
│   └── editor/
│       ├── AssetBrowser.h         # Sprite-Auswahl des Map-Editors
│       ├── MapDocument.h          # Kartenmodell und sicheres Speichern
│       └── MapEditor.h            # Editorfenster und Bedienlogik
├── Assets/
│   ├── Animations/Characters/     # Spieler- und NPC-Animationen im .anim-Format
│   ├── Dialogues/                 # UTF-8-JSON-Dialogues für NPCs und Trigger
│   ├── Items/                     # Item-Bilder und JSON-Metadaten
│   ├── Maps/                      # Town1.map (Startkarte) und forest1.map
│   ├── Shaders/Combat/            # Shader für Treffer und Schadenszahlen
│   ├── Shaders/Effects/           # GLSL-Shader der Magieeffekte
│   ├── Shaders/Weather/           # GLSL-Shader für Regen, Nebel, Hitze und Schnee
│   ├── Sounds/                    # Klick, Angriff, Schritte und Münzaufnahme als WAV
│   ├── Sprites/
│   │   ├── Characters/            # Spieler- und NPC-Spritesheets
│   │   └── Environment/           # Umgebungs-Spritesheets
│   ├── UI/                        # Titelbildschirm
│   └── screenshots/               # README-Bilder, nicht Teil des Game-Builds
├── MyRPG.vcxproj                  # Visual-Studio-Projekt und Asset-Kopierschritt
├── MyRPG.slnx                     # Visual-Studio-Lösung
└── vcpkg.json                     # Abhängigkeiten: SFML und nlohmann-json
```

## 🗺️ Karten erstellen (`.map`)

Karten liegen als Textdateien unter `Assets/Maps/`. Leerzeilen und Zeilen, die mit `#` beginnen, werden ignoriert. Die Karte besteht aus diesen Anweisungen:

```text
MAP <mapId>
GROUND <spritePath> [tile=<x>,<y>,<breite>,<höhe>]
WEATHER <none|shaderName>
WALL_QUARTER_CELLS <x>,<y>[;<x>,<y>...]
OBJECT <id> <type> <x> <y> <spritePath> solid=<0|1> [tile=<x>,<y>,<breite>,<höhe>]
TRIGGER <id> <x> <y> <width> <height> <eventName> [glow=0|1] [spawn_x=<x> spawn_y=<y>]
```

Für `npc`-Objekte sind zusätzlich optionale Angaben möglich:

```text
OBJECT <id> npc <x> <y> <spritePath> solid=<0|1> [name=<url-kodierter-Name>] [savepoint=0|1] [walking_area=1] [walk_cells=<x>,<y>;...] [health=<positiveGanzzahl>] [infinite_health=0|1] [passive=0|1] [enemy=0|1]
```

- `MAP` setzt die erforderliche Karten-ID. `GROUND <spritePath> [tile=<x>,<y>,<breite>,<höhe>]` füllt den sichtbaren Kartenbereich mit dem ganzen Standard-Bodensprite oder dem optionalen Texturausschnitt als 64 × 64 große Kacheln. Ungültige oder mehrfache Tile-Angaben verhindern das Laden; liegt der Ausschnitt außerhalb der Textur, wird ein Fehler gemeldet und ein grüner Ersatzboden angezeigt.
- `WEATHER` ist optional und setzt das Standardwetter auf `none` oder den Dateinamen eines Wetter-Shaders ohne `.frag`, zum Beispiel `rain` für `rain.frag`; ohne Angabe gilt `none`. Alle `.frag`-Dateien unter `Assets/Shaders/Weather/` werden beim Start automatisch erkannt und vorgeladen. Ein neuer Effekt benötigt keinen Codeeintrag; er ist nach dem nächsten Build und Spielstart verfügbar. Ungültige oder mehrfache Angaben verhindern das Laden der Karte. Das Wetter wird über der Spielwelt, aber unter UI und Kartenübergang gezeichnet und pausiert im Einstellungsmenü. Wenn ein Shader nicht verfügbar ist, wird der Fehler auf stderr gemeldet und der Effekt nicht gezeichnet.
- `WALL_QUARTER_CELLS` speichert optionale Wandfelder als ganzzahlige 32-Pixel-Rasterindizes, höchstens 16384 unterschiedliche Felder. Die ältere Direktive `WALL_CELLS` mit 64-Pixel-Feldern bleibt lesbar; beide Formate dürfen nicht gemeinsam oder mehrfach vorkommen. Ohne Wanddirektive gibt es keine Wandfelder.
- `OBJECT` platziert ein Sprite in Weltkoordinaten; das optionale `tile=` wählt einen Ausschnitt des Spritesheets. `ground` bezeichnet Bodenobjekte und `scenery` Dekoration; beide Typen rasten beim Platzieren und Verschieben auf das 64-Pixel-Raster ein. `wall` steht für Wände/Barrieren und `npc` für Charaktere; diese Typen sind frei positionierbar. Der frühere Typ `untergrund` bleibt lesbar; neue oder geänderte Bodenobjekte speichert der Editor als `ground`, unveränderte Zeilen bleiben erhalten.
- `solid` legt unabhängig vom Objekttyp fest, ob das Objekt den Spieler blockiert: `solid=1` aktiviert die Kollision, `solid=0` lässt den Spieler hindurch. Auch `scenery`, `wall` und `npc` blockieren also nur, wenn `solid=1` gesetzt ist. Für Boden- und Deko-Objekte, die begehbar sein sollen, wird üblicherweise `solid=0` verwendet.
- Bei `npc` legt `name` den Anzeigenamen und damit den Namen der optionalen Dialoguedatei unter `Assets/Dialogues/` fest. `savepoint=1` aktiviert den Speicherdialog nach der Begrüßung; die Option lässt sich im NPC-Eigenschaftenpanel des Map-Editors setzen. Standard ist `0`. `walking_area=1` aktiviert die freie Bewegung innerhalb der mit `walk_cells` angegebenen 64-Pixel-Rasterfelder. Das Startfeld des NPCs sollte in dieser Liste enthalten sein.
- `health`, `infinite_health`, `passive` und `enemy` gelten ausschließlich für NPCs und dürfen jeweils nur einmal angegeben werden. Ohne Angaben gelten 100 HP, endliches Leben, Passivität und `enemy=0`; beim `TrainingDummy1` sind `infinite_health=1` und `enemy=1` die Asset-Vorgaben, bei `enemy_bandit_1` dagegen `passive=0` und `enemy=1`. Explizite Flags überschreiben diese Vorgaben. Ungültige, mehrfache oder nicht positive HP-Angaben verhindern das Laden.
- `TRIGGER` definiert ein rechteckiges Ereignisgebiet in Weltkoordinaten. Das Ereignis wird beim Betreten ausgelöst; nach Verlassen kann es bei erneutem Betreten wieder ausgelöst werden. Der Ereignisname `none` bedeutet, dass beim Betreten nichts ausgelöst wird; er unterscheidet sich von `weather_none`, das das Wetter ausschaltet. `glow` ist optional und standardmäßig `0`. Mit `glow=1` erhält das Gebiet einen pulsierenden, additiven Shader-Glow. Das ist nur Darstellung und ändert weder Auslösung noch Kollision; der Glow ist auch im Release-Build sichtbar. Wenn Shader nicht unterstützt werden, wird stattdessen ein einfaches Rechteck gezeichnet. Debug-Markierungen der Trigger bleiben auf Debug-Builds beschränkt.

Beispiel:

```text
MAP 02_Dorf_Silberbach
GROUND Assets/Sprites/Environment/Town1/Town1.png tile=0,0,128,128
WEATHER rain
OBJECT rock_01 scenery -192 -64 Assets/Sprites/Environment/Town1/Town1.png solid=1 tile=768,384,128,128
OBJECT path_01 ground -64 0 Assets/Sprites/Environment/Town1/Town1.png solid=0 tile=768,0,128,128
TRIGGER magic_fire 480 672 64 64 magic_fire glow=1
TRIGGER screen_shake_test 1248 672 64 64 screen_shake glow=1
TRIGGER clear_weather 544 480 64 64 weather_none glow=1
```

`dialogue` lädt `Assets\Dialogues\<Trigger-ID>.json`, beispielsweise für `TRIGGER erster_blick 0 128 64 64 dialogue` die Datei `erster_blick.json`:

```json
{
  "monologue": [
    "Hier beginnt mein Abenteuer.",
    "Was mich wohl erwartet?"
  ]
}
```

Die Hauptfigur blickt während des Monologues zum Bildschirm; das Spiel pausiert. Linksklick, `E`, Enter oder Leertaste zeigen den nächsten Absatz. Nach dem letzten Absatz oder bei `Esc` wird die vorherige Blickrichtung wiederhergestellt. Nach Verlassen und erneutem Betreten startet der Monologue erneut. Die Datei wird jedes Mal neu geladen; fehlende oder ungültige Dateien werden als Fehler gemeldet. NPC-Dateien verwenden weiterhin `greeting` und behalten ihren bisherigen Standarddialogue.

`magic_<name>` startet beim Betreten den vorhandenen Effekt gleichen Namens an der Spielerposition, zum Beispiel `magic_fire` für `Assets/Shaders/Effects/magic_fire.frag`. Der Lightning-Trigger startet zusätzlich einen Screen Shake.

`screen_shake` startet unabhängig von einem Magieeffekt einen kurzen Screen Shake (Stärke 8 Pixel, Dauer 0,32 Sekunden). Nach Verlassen und erneutem Betreten der Zone wird er erneut ausgelöst. Die Testzone `screen_shake_test` liegt auf Town1 bei x=1248, y=672. Wetter-Overlay und UI bleiben bildschirmfest.

Trigger-Ereignisse der Form `weather_<shaderName>` schalten auf den gleichnamigen automatisch erkannten Shader um; `weather_none` schaltet das Wetter aus. Beispielsweise aktiviert `weather_rain` die Datei `rain.frag`. Das Wetter bleibt bis zur nächsten Änderung aktiv. Beim erfolgreichen Kartenwechsel übernimmt die Zielkarte ihr eigenes Standardwetter; schlägt der Wechsel fehl, bleibt das bisherige Wetter erhalten. Auf Town1 liegen die Wetterzonen bei y=480: Regen, Nebel, aus, Hitze und Schnee von x=288 bis x=800.

`Load_<dateiname>` lädt `Assets/Maps/<dateiname>.map`, zum Beispiel lädt `Load_0002_Cave` die Datei `Assets/Maps/0002_Cave.map`. Der Dateiname ohne Endung darf keine Leerzeichen oder Pfadtrennzeichen enthalten; die `MAP`-ID in der Datei muss vorhanden sein, aber nicht dem Dateinamen entsprechen. Neue Karten benötigen keinen Codeeintrag. Die optionalen Trigger-Angaben `spawn_x` und `spawn_y` legen gemeinsam die Zielposition fest; ohne sie gilt `(0, 0)`. So können verschiedene Übergänge unterschiedliche Einstiegspunkte verwenden. Die Zielposition sollte frei von Hindernissen und nicht innerhalb eines sofort zurückführenden Triggers liegen. Wenn das Laden fehlschlägt, bleibt die bisherige Karte aktiv und ein Fehler wird auf stderr ausgegeben. Die Startkarte ist weiterhin in der Engine festgelegt.

## 🛠️ Technologie

- **C++20**, **SFML 3** und **nlohmann-json** (Bibliotheken über vcpkg)
- **Windows** mit Win32-Einstiegspunkt
- **Visual Studio**-Projektdatei `MyRPG.vcxproj`

## 🔭 Ausblick

Der spielbare Prototyp umfasst bereits benannte Spielstände mit Spielzeit, manuelle Speicherpunkte, einen Map-Editor, datengetriebene Karten und Trigger, Dialogues und Monologe, Nahkampf, aktive Gegner-KI, Spieler-HP, Münzen, Ausdauer, Controller-Unterstützung sowie Magie-, Wetter- und Soundeffekte. Noch offen sind unter anderem erweiterte Gegner-KI und Wegfindung, Tod und Respawn, Inventar und Progression, Quests, Dialogoptionen, Hintergrundmusik sowie Skript- und Cutscene-Unterstützung. Das langfristige Ziel bleibt, eigene Adventures möglichst ohne Programmierkenntnisse erstellen zu können; eine allgemeine Skript-Laufzeit und vollständige Content-Werkzeuge sind noch nicht vorhanden.

### TODO

- [ ] Eigene Sounds für Treffer am Spieler und an Gegnern sowie fürs Blocken ergänzen.

## 🔧 Entwicklungshinweise

- Änderungen und neue Asset-Standards mit dem [Design-Dokument](./DesignDocument.md) abstimmen und dort dokumentieren.
- Bewegung weiterhin Delta-Time-basiert halten und diagonale Eingaben normalisieren.
- Debug-Informationen und Trigger-Markierungen ausschließlich im Debug-Build anzeigen.
- Game-Assets unter `Assets/` ablegen; sie werden beim Build automatisch mitkopiert. `Assets/screenshots/` ist ausschließlich für README-Bilder bestimmt und wird nicht in den Build kopiert.

---

*Für Details zu Architektur und Datenformaten siehe [DesignDocument.md](./DesignDocument.md).*
