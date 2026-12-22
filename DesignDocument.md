# Game Design Document (GDD)

## 0. Dokument-Info
- **Kommentarsprachenregel:** Quellcode-Kommentare, Inline-Kommentare und technische Dokumentationskommentare werden auf Englisch geschrieben.
- **Projektname:** MyRPG
- **Version:** v1.0
- **Stand:** 19.12.2026
- **Autor(en):** Ihr Name
- **Status:** Prototyp

---

## 1. Vision & Elevator Pitch
### Kurzbeschreibung (1–3 Sätze)
MyRPG ist ein spielbarer RPG-Prototyp für Windows, geschrieben in C++ mit SFML. Karten, Editor, Dialogues, Speichern, Nahkampf, Gegner, Münzen und Effekte bilden die Grundlage für weitere Spielsysteme.

### Genre & Perspektive
- **Genre:** RPG (aktuell als Framework/Grundgerüst)
- **Perspektive (z. B. Top-Down, 2D-Side, First Person):** Top-Down (2D)

### Zielgruppe
- **Alter:** 16+
- **Spielertyp:** Spieler mit Interesse an klassischem RPG-Gameplay
- **Erfahrung (Casual/Hardcore):** Casual

### Plattform(en)
- PC (Windows)

### USP (Alleinstellungsmerkmal)
Technisch sauberes, erweiterbares RPG-Grundgerüst mit Delta-Time-basierter Bewegung und klar dokumentierter Architektur.

---

## 2. Core Gameplay Loop
### Hauptschleife
1. Eingabe über Tastatur, Maus oder aktivierten Controller lesen
2. Spielzustand mit Delta-Time aktualisieren (`UpdateGame`)
3. Szene pro Frame rendern (`RenderGame`)
4. Frame präsentieren (`window.display`)

### Session-Ziel (pro 5–15 Minuten)
Aktuell: Karten erkunden, mit NPCs interagieren, kämpfen, Münzen sammeln und den Spielfortschritt speichern.

### Langfristiges Ziel (Metaprogression)
Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf

---

## 3. Spielerfantasie & Spielgefühl
### Spielerrolle
Steuerung eines einzelnen Spieler-Avatars in einer kamerageführten 2D-Spielwelt.

### Gewünschtes Gefühl
- Spannung: Ruhig mit punktuellen Peaks
- Entdeckung: Mittel
- Machtfantasie: Langsames Wachstum
- Risiko/Belohnung: Ausgewogen

---

## 4. Kernsysteme
### 4.1 Bewegung
- Laufgeschwindigkeit: 220 px/s (`Player.speed`)
- Sprint: Linke oder rechte Umschalttaste bei gleichzeitiger Bewegung; 1,65-fache Laufgeschwindigkeit. Die Ausdauer beträgt 100 Punkte, sinkt beim tatsächlichen Sprinten um 27 Punkte/s und regeneriert ohne Sprinten um 36 Punkte/s. Wird sie beim Sprinten vollständig verbraucht, bleibt sie beim Weitergehen auf null, bis der Spieler stehenbleibt. Bei leerer Ausdauer ist Sprinten bis zum Loslassen der Umschalttaste gesperrt. Jeder gestartete Schlag verbraucht die gesamte Ausdauer; während der Schlaganimation regeneriert sie nicht.
- Kollision: Spieler und NPCs werden durch als solide markierte Kartenobjekte und solide NPCs blockiert. Spieler- und NPC-Hitboxen sind konfigurierbar; Debug-Builds zeigen ihre Konturen.

### 4.2 Kampf
- Echtzeit / Rundenbasiert: Echtzeit
- Schlaganimation: Läuft mit doppelter Geschwindigkeit.
- Primärwaffen: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Sekundärfähigkeiten: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Basisschaden des Spielers: 10 pro Schlag (`Player::attackDamage`); Level und Waffen sollen diesen Wert später erhöhen.
- Ausdauerabhängiger Schaden: Die Ausdauer unmittelbar vor Schlagbeginn bestimmt den Schaden für alle Ziele dieses Schlags. Bei höchstens 10 % Ausdauer ist der Schaden null, bei voller Ausdauer entspricht er dem Basisschaden. Dazwischen gilt mit `x = (Ausdaueranteil - 0,1) / 0,9` die Kurve `Basisschaden * (0,49 * sqrt(x) + 0,51 * x^80)`, auf ganze Schadenspunkte abgerundet und unterhalb des Basisschadens begrenzt. Bei 95 % Ausdauer sind es weniger als 50 % des Basisschadens; bei 60 % sind es bei 10 Basisschaden 3 Schadenspunkte. Durch das Abrunden kann auch oberhalb von 10 % noch null Schaden entstehen; solche Schläge zeigen eine Schadenszahl `0`, lösen aber keine Trefferpose aus.
- Nahkampftreffer: Einmal zur Mitte der Schlaganimation werden ausschließlich lebende NPCs mit aktivierter Checkbox `Enemy` vor der Spieler-Hitbox getroffen. Normale NPCs (`enemy=0`) erhalten weder Schaden noch Trefferpose oder Schadenszahl, auch nicht über direkte Schadensaufrufe. Die Schlagfläche reicht 48 Welteinheiten nach vorne und ist 48 Welteinheiten breit; die NPC-Hitbox muss überlappen. Ziele hinter dem Spieler oder außerhalb der Fläche werden nicht getroffen. Während eines Schlags entsteht kein mehrfacher Schaden am selben Ziel.
- Schadenstypen: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Trefferfeedback: Der TrainingDummy zeigt nach einem Treffer mit positivem Schaden 0,2 Sekunden lang Frame 2 und anschließend wieder Frame 1. Keine Idle- oder Laufanimation. Jeder Gegnertreffer, auch mit null Schaden, unterbricht einen laufenden Angriff und sperrt neue Angriffe für 0,5 Sekunden; weitere Treffer starten die Sperre neu. Der Gegner blitzt 0,15 Sekunden hell auf. Bei voller Ausdauer zu Schlagbeginn rutscht ein überlebender Gegner über 0,2 Sekunden ein Kartenfeld (64 Welteinheiten, hier als ein Meter verwendet) in Schlagrichtung zurück, höchstens bis zu einem Hindernis. Pause, Dialogue und Kartenübergang halten Angriffssperre, Aufblitzen und Rückstoß an; diese werden nicht gespeichert. Trefferpose, Feedback und Schaden funktionieren auch im Release; Trefferprotokolle sind ausschließlich Debug-Ausgaben.
- Spielertreffer: Ein gegnerischer Schlag trifft einmal zur Mitte seiner Animation, wenn der Spieler noch höchstens 40 Welteinheiten entfernt im vorderen Schlagbereich steht und der Nahkampfweg frei ist. Jeder Treffer verursacht vorerst 10 Schaden. Der Spieler blitzt wie ein Gegner 0,15 Sekunden hell auf, auch bei einem Block oder null Schaden, und zeigt 0,25 Sekunden lang die Einzelpose in Richtung vom Gegner weg; der Treffer selbst verschiebt ihn nicht und ändert seine Blickrichtung nicht. Bewegung und Schlag bleiben möglich, ein laufender Schlag wird nicht abgebrochen und seine Animation hat Vorrang vor der Trefferpose; das Aufblitzen bleibt auch während des Schlags sichtbar. Interaktion und Magietest bleiben während der Trefferreaktion gesperrt. Weitere Treffer starten die Reaktion neu. Pause und Dialogues halten die Zeit an, Kartenwechsel und Spielinitialisierung löschen die Reaktion. Das Aufblitzen funktioniert in Debug und Release.
- Blocken: Jeder tatsächliche Gegnertreffer wird unabhängig mit 10 % Wahrscheinlichkeit geblockt. Dabei reduziert der Blockwert 5 den Schaden bis mindestens null. Über dem Spieler erscheint allein der tatsächlich von den HP abgezogene Schaden; neben der Gesundheitsleiste erscheint 1,5 Sekunden lang `Blocked` mit dem tatsächlich absorbierten Schaden (höchstens 5). Ein weiterer Block ersetzt und verlängert diese Anzeige. Die Anzeige pausiert mit dem Spiel und wird beim erfolgreichen Kartenwechsel und bei Spielinitialisierung gelöscht. Statt der Trefferpose erscheint die Blockpose der gleichen Richtung für 0,25 Sekunden; dieselben Regeln für Bewegung, Schlag, Interaktion und Magietest gelten auch bei vollständig absorbiertem Schaden. Die nächste Trefferreaktion ersetzt die vorherige.
- Schadenszahlen: Jeder NPC- und Spielertreffer zeigt den Schadenswert oberhalb der Trefferposition, auch bei null Schaden, unendlichem Leben und beim letzten Treffer eines besiegten NPCs. Auch bei bereits leeren Spieler-HP zeigt jeder weitere Treffer seinen Schadenswert. Die rote Zahl mit dunkler Kontur springt wie ein Ball dreimal mit abnehmender Höhe, bewegt sich dabei pro Treffer zufällig nach links oder rechts und blendet nach 0,9 Sekunden aus, statt dauerhaft aufzusteigen. Die seitliche Flugweite beträgt zufällig 24 bis 48 Pixel; Richtung und Weite bleiben während der Anzeige unverändert. Ihre Größe wächst linear von 75 % der Atlasgröße bei 0 Schaden bis 150 % bei 1000 Schaden und bleibt darüber auf diesem Maximum; maßgeblich ist der angezeigte Wert. Bei einem Spielerschlag mit voller Ausdauer zu Schlagbeginn ist die Zahl zusätzlich 30 % größer und die Animation dauert 1,2 Sekunden. Eingehende Spielertreffer und andere Treffer bleiben unverstärkt. Mehrere Treffer behalten separate Anzeigen. Die Zahlen sind weltverankert, folgen Kamera und Kamera-Shake und bleiben über Wettereffekten lesbar, unter HUD und Karten-Fade. Bei Pause steht die Animation still; erfolgreiche Kartenwechsel und Spielinitialisierung entfernen alte Zahlen. Die Anzeige ist in Debug und Release verfügbar und wird nicht im Spielstand gespeichert.

### 4.3 Ressourcen
- Gesundheit: Der Spieler startet mit maximal 50 HP; Schaden reduziert sie bis auf null. Bei null HP bleibt das Spiel unverändert spielbar, Tod und Respawn folgen später. Erfolgreiches Speichern bei einem NPC stellt die HP auf das Maximum und speichert diesen Wert; bei Abbruch oder Speicherfehler bleiben die aktuellen HP unverändert. Laden übernimmt den gespeicherten Wert ohne zusätzliche Heilung. Der aktuelle Spieler-HP-Wert wird im Spielstand gespeichert und beim Kartenwechsel beibehalten; ältere Spielstände ohne HP laden mit 50. NPCs haben standardmäßig 100 HP, optional über `health=` in der Karte festgelegt. Schaden reduziert endliche HP bis auf null; besiegte NPCs werden nicht mehr gezeichnet, bewegt, angesprochen oder als Hindernis berücksichtigt. `Unendlich leben` lässt HP unverändert und ermöglicht dennoch Trefferfeedback. Der TrainingDummy startet mit unendlichem Leben. NPC-HP werden noch nicht im Spielstand gespeichert und beim Kartenladen zurückgesetzt.
- Ausdauer: 100 Punkte; wird für Sprinten verbraucht und regeneriert mit 36 Punkten/s, solange nicht gesprintet wird. Nach vollständigem Verbrauch beim Sprinten beginnt die Regeneration erst beim Stillstand. Jeder gestartete Schlag setzt sie auf null; nach der Schlaganimation regeneriert sie wieder.
- Mana: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Währung und Loot: Der Spieler startet mit 0 Münzen. Loot ist als erweiterbarer Gegenstands-Drop modelliert; aktuell besteht Gegner-Loot ausschließlich aus Münzen. Beim Besiegen eines Gegners besteht vorläufig eine Chance von 30 % auf 1 bis 5 gleichverteilt zufällige Münzen; mit 70 % Wahrscheinlichkeit fällt kein Loot. Ein Loot-Haufen springt an der Bodenposition des Gegners auseinander und glitzert nach der 0,65 Sekunden langen Landung; die pixelartige Münzdarstellung wird im eigenen Renderer erzeugt und benötigt kein Sprite-Asset. Nach der Landung wird Loot mit der Interaktionstaste aufgehoben, wenn es wie ein ansprechbarer NPC vor dem Spieler innerhalb von 100 Welteinheiten und seitlich höchstens 48 Welteinheiten steht. Nur das nächste gültige Ziel wird angesprochen oder aufgehoben; bei gleichem Abstand hat ein NPC Vorrang. Beim Aufheben werden die Münzen gutgeschrieben und im HUD angezeigt. Loot blockiert Spieler und NPCs bereits während des Sprungs mit einer 32 × 16 Welteinheiten großen Bodenhitbox; Figuren, unter denen Loot entsteht, können sich davon entfernen. Loot bleibt bis zum Einsammeln auf der aktuellen Karte und pausiert bei Pause, Dialogues und Kartenübergängen. Ein erfolgreicher Kartenwechsel, Spielinitialisierung oder Laden entfernt nicht eingesammeltes Loot; ein fehlgeschlagener Kartenwechsel erhält es. Nur eingesammelte Münzen werden gespeichert. Jeder Gegner kann pro Leben nur einmal Loot droppen; unsterbliche Gegner und normale NPCs droppen nicht. Kartenwechsel erhalten den Münzstand, laden Gegner aber wie bisher neu. Ältere Spielstände ohne `coins` laden mit 0. Ungültige Münzwerte verhindern das Laden.
- Münzfeedback: Beim erfolgreichen Einsammeln ertönt ein Münzklang, der Münzwert leuchtet 0,3 Sekunden auf und ein `+Betrag` steigt eine Sekunde lang neben der Anzeige auf und blendet aus. Zusätzlich steigt derselbe Betrag über dem Spieler auf, springt dreimal mit abnehmender Höhe und blendet aus; er folgt dem Spieler und Kamera-Shake. Aufeinanderfolgende Anzeigen bleiben getrennt. Das Feedback pausiert bei Pause, Dialogues und Kartenübergängen und wird bei erfolgreichem Kartenwechsel, Spielinitialisierung und Laden entfernt; es wird nicht gespeichert und funktioniert in Debug und Release.
- Das aktuelle Münz-Loot wird mit abgerundeten Pixel-Art-Konturen, dunklem Rand und goldener Prägung gezeichnet; Sprung und Glitzern bleiben erhalten.
- Verbrauchsgegenstände: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf

### 4.4 Progression
- Levelsystem: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Skilltree: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Ausrüstung: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Freischaltungen: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf

### 4.5 Gegner/KI
- Trainingsziel: `TrainingDummy1.png`, stationär mit unendlichem Leben, `passive=1` und `enemy=1`. Auf Town1 steht ein Exemplar; seine Position ist im Map-Editor frei festgelegt.
- Aktiver Gegner: Auf `forest1` steht nahe dem Nordeingang ein Wildschwein-Bandit bei `(2368, 352)` mit 20 HP, `solid=1`, `enemy=1`, `passive=0` und aktivierter Walking Area (Spalten 36 bis 38, Zeilen 4 bis 6). Sprite: `Assets/Sprites/Characters/enemy_bandit_1.png` (512×1536, Frames 128×128); Animation: `Assets/Animations/Characters/enemy_bandit_1.anim`, zwölf Richtungsclips mit je vier Frames und 0,33 Sekunden pro Frame. Für dieses Asset gelten bei NPCs aktive Gegner-Defaults (`enemy=1`, `passive=0`); es ist derzeit nicht in der NPC-Auswahl des Editors sichtbar.
- Gegnerlevel: Gegner haben vorerst Level 1; höhere Level und deren Auswirkungen folgen später.
- Gegnerstatus: Die eigene NPC-Checkbox `Enemy` legt fest, ob der Charakter schlagbar ist. Normale und bisherige NPCs sind standardmäßig keine Gegner; beim TrainingDummy und Banditen ist die Option standardmäßig aktiv. `Enemy` ist unabhängig von `Passiv` und `Unendlich leben`: Ein passiver Gegner kann getroffen werden, greift aber nicht an.
- Passivität: Die NPC-Checkbox `Passiv` bedeutet, dass der Charakter nicht angreift. Bestehende NPCs bleiben standardmäßig passiv. Lebende, nicht-stationäre Gegner mit `enemy=1` und `passive=0` nutzen die aktive KI aus `EnemyAI.h`; aktive Gegner können nicht angesprochen werden.
- Aktive KI: Ohne Aggro gilt die bestehende Walking-Area-Patrouille mit 90 Welteinheiten/s. Der Gegner erkennt den Spieler innerhalb von 240 Welteinheiten und im 100°-Sichtkegel um die aktuelle Blickrichtung oder innerhalb eines kreisförmigen Nahbereichs von 60 Welteinheiten unabhängig von der Blickrichtung. Kegelgrenzen und Reichweitengrenzen zählen dazu. Im Editor gesetzte Wandfelder verdecken die direkte Sicht zwischen Gegner- und Spielerposition in beiden Bereichen; bereits eine Berührung der Wandkante oder -ecke blockiert. Andere Objekte verdecken die Sicht nicht. Nach Erkennung im Nahbereich oder erfolgreicher Warnphase folgt der Gegner mit 180 Welteinheiten/s auch außerhalb seiner Walking Area und verfolgt den Spieler mindestens zehn Sekunden lang, auch ohne Sichtkontakt. Danach bleibt die Aggro bestehen, solange der Spieler im Sichtkegel oder Nahbereich sichtbar ist; sobald dies nicht mehr zutrifft, endet die Aggro und ein laufender Angriff wird abgebrochen. Die zehn Sekunden werden durch weiteren Sichtkontakt nicht zurückgesetzt. Der Gegner kehrt mit 90 Welteinheiten/s entlang seines Hinwegs zum Ausgangspunkt zurück und patrouilliert dort wieder innerhalb seiner Walking Area. Ohne Walking Area kehrt er ebenfalls zum Ausgangspunkt zurück und bleibt stehen. Während der Rückkehr wird der Spieler nicht erneut entdeckt; nach der Ankunft kann sofort neue Aggro entstehen. Hindernisse und der Spieler können die Rückkehr blockieren; der Gegner wartet dann und versucht es weiter. Verfolgung und Rückkehr berücksichtigen Wände, solide Objekte und die Spieler-Hitbox; eine vollständige Wegfindung ist noch nicht implementiert. Bei höchstens 40 Welteinheiten Abstand und freiem Nahkampfweg stoppt der Gegner, richtet sich zum Spieler aus und spielt seinen vorhandenen Richtungs-Angriffsclip ab. Danach greift er erneut an oder verfolgt einen entfernten Spieler weiter. Während eines Schlags bleiben Position und Blickrichtung fest. Treffer verursachen Spielerschaden wie unter Spielertreffer beschrieben. Pause, Dialogues und Kartenwechsel pausieren die KI; Aggro, Rückweg und Angriffszustand werden nicht gespeichert. Verhalten und Animationen funktionieren in Debug und Release.
- Erkennungswarnung: Bei Entdeckung im Sichtkegel außerhalb des Nahbereichs bleibt der Gegner eine Sekunde stehen und zeigt in Debug und Release ein gelbes Ausrufezeichen über dem Kopf. Verlässt der Spieler während dieser Zeit Sichtkegel und Nahbereich oder verdeckt eine Wand die Sicht, endet die Warnung ohne Aggro; der Gegner patrouilliert wieder. Betritt der Spieler den Nahbereich bei freier Sicht, beginnt die Aggro sofort, auch während einer laufenden Warnung; das Ausrufezeichen erscheint dann noch 0,5 Sekunden. Nach Ablauf der Kegelwarnung oder sofortiger Naherkennung beginnt die oben beschriebene mindestens zehnsekündige Verfolgung. Die Warn- und Anzeigezeit pausiert mit der KI und wird nicht gespeichert; Rückstoß kann den Gegner währenddessen verschieben.
- Sichtbereiche: Nur im Debug-Build zeigen aktive, lebende und nicht stationäre Gegner ihren Sichtkegel und den Nahbereich als transparente Flächen mit Kontur; Wandfelder schneiden beide Bereiche optisch ab. Die Darstellung folgt Blickrichtung, Kamerazoom und Kamera-Shake und bleibt auch nach Aktivierung der Aggro sichtbar; passive Gegner und normale NPCs zeigen keine Sichtbereiche.
- Verhaltensmuster weiterer Gegner: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Boss-Design: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf

---

## 5. Regeln, Sieg/Niederlage, Balancing
### Siegbedingungen
Geplant: Hauptstory abschließen; derzeit gibt es noch keine Siegbedingung.

### Niederlagebedingungen
Geplant sind Tod und Fortsetzung über einen Spielstand; ein Checkpoint-System mit Penalty ist optional. Derzeit bleibt das Spiel bei 0 HP spielbar.

### Schwierigkeit
- Modus(e): Ein Modus vorerst
- Skalierung: Keine Skalierung vorerst

### Balancing-Prinzipien
- Delta-Time-basierte Bewegung für konsistentes Verhalten über verschiedene Framerates
- Normalisierung diagonaler Bewegung, damit keine Richtungs-Vorteile entstehen

---

## 6. Welt-, Level- und Content-Design
### Weltstruktur
- Lineare Regionen

### Biome/Regionen
- Town1 und die verbundene Waldkarte forest1 sind vorhanden; weitere Regionen sind offen.

### Level-Pacing
- Intro: Bewegungs- und Input-Basis steht
- Midgame: Freieres Regionen-Fortschreiten
- Endgame: Story-Finale mit Bossfokus

### Checkpoints/Respawn
Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf

### Quests/Inhalte
- Hauptquests: Start mit Hauptstory und Welt; weitere Inhalte folgen schrittweise
- Nebenquests: Ergänzungen kommen nach und nach dazu
- Zufallsereignisse: Nein, vorerst keine

---

## 7. Narrative Design
### Prämisse
Story-driven Action RPG

### Hauptfiguren
- Name: Start ohne festen Namen; spätere freie Benennung durch Spieler
- Rolle: Steuerbare Hauptfigur
- Motivation: Noch nicht festgelegt (Story steht noch nicht fest)

### Story-Struktur (3 Akte oder Kapitel)
- Akt/Kapitel 1: Ruhiger Start mit Mysterium
- Akt/Kapitel 2: Man bekommt eine vorher noch unbekannte Fähigkeit
- Akt/Kapitel 3: Mehrdeutiges Ende

### Dialogue- und Tonalitätsregeln
Mischung aus ernst und leicht humorvoll

---

## 8. UX, UI und Steuerung
### Eingabe
- Tastatur/Maus: WASD + Pfeiltasten für Bewegung; linke oder rechte Umschalttaste sprintet bei gleichzeitiger Bewegung. Leertaste löst außerhalb von Menüs und Dialogues eine einmalige Schlaganimation in Blickrichtung aus. Während des Schlags bleiben Bewegung und Richtung gesperrt; diagonale Blickrichtungen verwenden wie im Stillstand die linke bzw. rechte Richtung. Erneutes Drücken während des Schlags wird ignoriert. Der Schlag verursacht einmalig ausdauerabhängigen Schaden an als `Enemy` markierten NPCs im Nahkampfbereich vor dem Spieler; der Basisschaden beträgt 10. `M` startet testweise einen Magieeffekt an der aktuellen Spielerposition. `E` spricht den nächsten NPC im Blickfeld innerhalb von 100 Welteinheiten an; dieser dreht sich zum Spieler und öffnet einen Dialogue. Linksklick, `E`, Enter oder Leertaste zeigen den nächsten Absatz bzw. schließen nach dem letzten Absatz; Esc schließt den Dialogue sofort.
- `E` hebt auch gelandetes Loot vor dem Spieler auf; die gemeinsame Interaktion wählt das nächste gültige Ziel.
- Spieleingaben werden nur angenommen, solange das Fenster den Fokus hat. Bei Fokusverlust wird die Bewegung gestoppt; das Spiel läuft ansonsten weiter.
- Controller: SFMLs herstellerunabhängige Joystick-Schnittstelle verwendet standardmäßig das erste verbundene Gerät. Im Controller-Untermenü kann stattdessen ein erkanntes Gerät ausgewählt und die standardmäßig ausgeschaltete Steuerung aktiviert werden. Die Auswahl wird anhand von Hersteller-ID, Produkt-ID, Gerätename und Reihenfolge identischer Geräte gespeichert und beim erneuten Verbinden wiedergefunden; fehlt das gewählte Gerät, zeigt das Menü dies an und kein anderes Gerät übernimmt dessen Eingaben. Bei identischen Geräten kann sich ihre Reihenfolge nach dem Umstecken ändern. Die Belegung gilt geräteübergreifend und muss bei Bedarf angepasst werden. X/Y und, falls vorhanden, das Steuerkreuz (PovX/PovY) bewegen die Figur und navigieren Menüs mit 50 % Totzone. Die vier Richtungen lassen sich zusätzlich einzeln mit einer Taste oder durch Auslenken einer Stick- bzw. Steuerkreuzachse belegen; konfigurierte Achsrichtungen haben Vorrang vor der Standardzuordnung derselben Achsrichtung. Eine Achse muss nach Beginn der Zuweisung zunächst in der Neutralzone sein. Sprint, Schlag, Interaktion/Bestätigen, Magie, Pause/Zurück und die Spielstandaktionen Löschen, Neu und Laden lassen sich einzeln durch Drücken einer Taste des gewählten Geräts belegen. Standardmäßig sind keine individuellen Belegungen gesetzt, da deren Nummern vom Gerät abhängen. Eine neu vergebene Taste bzw. Achsrichtung wird bei einer vorherigen Aktion entfernt; Esc bricht die Belegung ab. Die Belegung funktioniert auch bei ausgeschaltetem Controller, Tastatur und Maus bleiben jederzeit verfügbar. Spielernamen benötigen weiterhin Tastatureingabe. Geräte müssen von SFML als Joystick erkannt werden; Achsen und Tastennummern können geräteabhängig sein.

### HUD
- Aktuell: Gesundheit, Ausdauer, Münzstand und optional FPS; XP und Level sind für ein späteres Progressionssystem vorgesehen.
- Über den Leisten steht links der Münzstand neben einem kleinen pixelartigen Goldmünzensymbol; das Symbol wird ohne zusätzliches Sprite-Asset gezeichnet. Die Anzeige ist in Debug und Release sichtbar und unabhängig von Debug- und FPS-Anzeigen.
- Unten links steht über der goldenen Ausdauerleiste die Gesundheitsleiste. Sie ist bei mindestens 50 % HP grün, darunter gelb und unter 20 % rot. Im roten Bereich pulsieren Füllung und Rahmen langsam und weich mit einer Periode von zwei Sekunden; der Rahmen hält die Warnung auch bei 0 HP sichtbar. Bei Pause und Dialogues steht die Animation still. Beide Leisten zeigen ihren aktuellen Wert und Maximalwert (50 HP bzw. 100 Ausdauer) und werden in beiden Builds unabhängig von Debug- und FPS-Anzeigen dargestellt.
- Optional: Weitere Elemente kommen später hinzu
- Die optionale FPS-Anzeige ist in Debug- und Release-Builds verfügbar und im Einstellungsmenü abschaltbar.
- Nur im Debug-Build: Karten-ID, Spielerkoordinaten und letztes Trigger-Ereignis; zusätzlich werden Trigger-Bereiche und das Debug-Raster sichtbar dargestellt. Im Release-Build entfallen diese Debug-Anzeigen; die Trigger-Funktion bleibt erhalten.
- Debug-Informationen und Trigger-Markierungen sind nur in Debug-Builds sichtbar. Die Debug-Konsole protokolliert außerdem angesprochene NPCs und erfolgreich geöffnete Dialogues mit der Absatzanzahl. Die FPS-Anzeige ist davon unabhängig.
- Spieler und NPCs verwenden dieselbe quadratische Hitbox für Kollisionen. Seitenlänge und vertikaler Versatz relativ zur jeweiligen Position werden im Code über `Player::hitboxSize` und `Player::hitboxOffsetY` festgelegt. Positive Versatzwerte verschieben die Hitbox nach unten; die Sprites bleiben davon unabhängig. Andere Objekte behalten ihre 64×64-Kollisionsfläche und nur Objekte mit `solid=1` blockieren. NPCs werden bei ihrer eigenen Bewegung weiterhin vom Spieler und soliden Objekten blockiert. Nur im Debug-Build zeigen ungefüllte Konturen diese Spieler- und NPC-Hitboxen: Spieler türkis, solide NPCs orange und nicht solide NPCs grau.
- Trigger lösen aus, sobald sich ihre Fläche mit der Spieler-Hitbox überlappt; eine reine Randberührung zählt nicht. Nach vollständigem Verlassen können sie erneut auslösen. Dies gilt auch im Release-Build und für Triggerwarnungen im Map-Editor.

### Menüs
- Hauptmenü: Der Titelbildschirm bietet `Spiel laden`, `Neues Spiel`, `Einstellungen` und `Spiel beenden`. `Einstellungen` öffnet das separate Einstellungsmenü; `Zurück` oder Esc kehrt ohne Warnung zum Titelbildschirm zurück. `Spiel laden` öffnet eine nach Spielstandnummer absteigende Liste mit Spielname (falls vorhanden), Karte, Spielzeit im Format Stunden:Minuten:Sekunden und den Aktionen `Laden`, `Löschen` und `Zurück`. Die gleiche Spielzeitspalte erscheint auch bei der Spielstandauswahl zum Speichern. Hoch/Runter wählt einen Stand, Links/Rechts wechselt die Seite, Enter/Leertaste lädt, Entf öffnet die Löschbestätigung und Esc kehrt zum Titel zurück. Zeilen und Schaltflächen sind auch per Maus bedienbar. `Neues Spiel` öffnet zuerst ein Namensfeld für bis zu 32 Zeichen. `Spiel starten` oder Enter bestätigt die Eingabe, legt einen eigenen Stand an und beginnt auf der Startkarte. `Abbrechen` oder Esc kehrt ohne neuen Stand zum Hauptmenü zurück.
- Beenden: Beim Schließen des Spielfensters während eines laufenden Spiels warnt eine Bestätigung, dass ungespeicherter Fortschritt verloren geht. Bestätigen beendet ohne Speichern; Ablehnen setzt das Spiel fort. Im Hauptmenü erscheint die Frage nicht.
- Pause: `Esc` öffnet im Spiel ein eigenes Pausenmenü mit `Spiel laden`, `Einstellungen` und `Zum Hauptmenue`; Esc schliesst es und setzt das Spiel fort. Die Spielstandliste zum Laden erscheint über der Spielwelt; Esc oder `Zurueck` führt zurück zum Pausenmenü. Die Einstellungen sind ein separates Untermenü; Esc oder `Zurueck` führt zum Pausenmenü. Das Spiel pausiert im Pausen- und Einstellungsmenü sowie während eines NPC-Dialogues, der Spielstandauswahl zum Speichern oder des Map-Editors; Bewegung, Trigger, Effekte und Kartenwechsel laufen in dieser Zeit nicht weiter. Auch während des Übernachtungs-Fades pausiert die Simulation.
- NPC-Dialogue: Ein klassisches blaues Textfenster erscheint über der Spielwelt. Der optionale Anzeigename des angesprochenen NPCs steht über dem Text; ohne Namen erscheint keine Namenszeile. Eine namensgleiche Dialoguedatei kann mehrere Begrüßungsabsätze festlegen; fehlt sie, erscheint der Standardtext `...`. Bei NPCs mit `Savepoint` folgt nach dem letzten Begrüßungsabsatz die Frage „Möchtest du übernachten? (Spiel speichern)“ mit Ja/Nein; Esc während der Begrüßung bricht ab. Pfeiltasten wählen, Enter/Leertaste/E bestätigen, Maus klickt die Antwort und Esc bedeutet Nein. Standardauswahl ist Nein. Ja öffnet dieselbe Spielstandliste wie beim Laden über der pausierten Spielwelt. Der aktive Stand ist vorausgewählt, sofern vorhanden. Enter/Leertaste oder `Überschreiben` speichert nach einer Warnung im ausgewählten Stand. `N` oder `Neuer Spielstand` öffnet eine Namenseingabe mit bis zu 32 Zeichen; Enter oder `Speichern` legt den Stand an, Esc oder `Abbrechen` kehrt zur Liste zurück. `L` oder `Laden` lädt den ausgewählten Stand nach einer Warnung vor Verlust des ungespeicherten Fortschritts, ohne zuvor zu speichern. `Entf` oder `Löschen` löscht nach Bestätigung, `Esc` oder `Zurück` bricht ab. Nach erfolgreichem Speichern wird das Bild kurz dunkel und wieder hell; bei Fehlern bleibt die Liste geöffnet und zeigt eine Fehlermeldung. Karl Nickel ist ein Savepoint. Für den Text wird die Windows-Menüschrift verwendet; falls sie nicht geladen werden kann, erscheint eine Fehlermeldung und das Spiel läuft weiter.
- Map-Editor: `F2` öffnet während des Spiels außerhalb von Kartenübergängen ein separates, in der Größe veränderbares Fenster. Die feste Editorfläche von 1280×800 (16:10) behält wie das Spielfenster ihr Seitenverhältnis durch zentriertes Letterboxing; Layout, Kartenansicht und Mausbedienung skalieren gemeinsam. Im Debug-Build ist er direkt verfügbar, im Release-Build nur bei der standardmäßig ausgeschalteten, gespeicherten Freigabe `map_editor_enabled`. Der Aktivierungsbutton im Einstellungsmenü ist ausgeblendet; bestehende Freigaben bleiben erhalten. Der Build-Schalter `MYRPG_MAP_EDITOR_ENABLED` in `src/BuildConfig.h` schließt bei `0` Editor und Release-Einstellung vollständig aus. Die Debug-Anzeigen im Spielfenster bleiben unabhängig davon auf Debug beschränkt. Karten können geöffnet, neu erstellt, gespeichert und erst über `Im Spiel uebernehmen` als aktuelle Karte mit gewählter Spielerposition aktiviert werden. Im Auswahlmodus erscheint für ausgewählte Sprite-Objekte ein Eigenschaftenmenü mit Solid-Checkbox; im Platziermodus legt die Checkbox die Solid-Vorgabe für neue Objekte fest. **Karte → Eigenschaften** öffnet einen Dialogue zur Festlegung von Standardboden (aus dem im Asset-Browser ausgewählten Sprite) und Standardwetter (Auswahl aus `none` und den erkannten Wettereffekten); die separaten Boden- und Wetter-Buttons der Werkzeugleiste entfallen. Die Kartenansicht lässt sich mit WASD oder den Pfeiltasten verschieben; die mittlere Maustaste bleibt als Alternative verfügbar. `Entf` entfernt das ausgewählte Objekt oder das oberste Objekt unter dem Mauszeiger; darunter liegende Objekte bleiben erhalten, ansonsten wird der Standardboden sichtbar, ohne ein neues Bodenobjekt anzulegen.
- Menüband im Map-Editor: **Datei**, **Karte**, **Bearbeitungsmodus** und **Werkzeuge** bündeln die Schaltflächen oben. Unter **Bearbeitungsmodus** sind `Platzieren`, `Auswahl (Tab)`, `Trigger (T)`, `Wand (B)` und `Start (P)` direkt anwählbar. Der aktive Modus ist blau markiert; die Hilfezeile erklärt den aktiven Modus oder die Schaltfläche unter dem Mauszeiger. Beim Überfahren von `Objekttyp` erklärt sie zusätzlich den aktuellen Typ: `scenery` und `ground` rasten beim Platzieren und Verschieben auf das 64-Pixel-Raster ein; `wall` und `npc` sind frei positionierbar. Kollision wird unabhängig vom Typ über `Solid` festgelegt. Zusätzlich zeigen Hover-Tooltips bei Schaltflächen, Asset-Einträgen und Eigenschaften kurze Erklärungen zu ihrer Wirkung und Bedienung. `Startpunkt` setzt die Spielerposition für die Übernahme ins Spiel und kehrt mit einem Klick auf die Karte oder mit `Esc` zum vorherigen Modus zurück. `Eigenschaften` in der Gruppe **Karte** öffnet die Karteneinstellungen; Trigger-Ereignisse und Glow stehen ausschließlich bei den Eigenschaften der ausgewählten Zone rechts. Die `Sheet-Ansicht (G)` steht oben unter **Werkzeuge**.
- Inventar: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf
- Settings: Im Hauptmenü öffnet der Button `Einstellungen` das separate Einstellungsmenü; im Spiel öffnet `Esc` zunächst das Pausenmenü und dessen `Einstellungen`-Eintrag dieses Untermenü. Hoch/Runter wählt VSync, das FPS-Limit, die FPS-Anzeige, `Controller-Einstellungen` oder die Rückkehr; Links/Rechts, Enter oder Leertaste ändern Werte. Ein Linksklick auf eine Einstellung ändert sie ebenfalls; beim FPS-Limit wird dabei der nächste Wert gewählt. Enter/Leertaste oder ein Klick auf `Controller-Einstellungen` öffnet das Untermenü mit Aktivierung und Tastenbelegung. Dort startet Enter/Leertaste oder ein Klick auf eine Belegung die Tastenzuweisung; `Esc` bricht diese ab und führt ansonsten wie `Zurück` wieder zu den Einstellungen. Aus den Einstellungen im Spiel führt `Zurück` ohne Bestätigung zum Pausenmenü; `Zum Hauptmenü` im Pausenmenü fragt vor der Rückkehr nach einer Bestätigung und speichert den Spielfortschritt nicht. Beim Öffnen vom Titelbildschirm führt `Zurück` ohne Bestätigung dorthin. Das FPS-Limit bietet 60, 120, 200 und unbegrenzt; standardmäßig ist VSync aus und das Limit unbegrenzt. Bei aktiviertem VSync ist das FPS-Limit ausgesetzt, ausgegraut und weder mit Tastatur noch Maus auswählbar; der gewählte Wert bleibt gespeichert und gilt wieder bei VSync aus. Die FPS-Anzeige ist bei neuen Einstellungen standardmäßig aus und in beiden Builds unabhängig von den Debug-Anzeigen einschaltbar; ältere Einstellungsdateien ohne `show_fps` verwenden `true`. Änderungen werden dauerhaft gespeichert und beim Start geladen. Das Menü verwendet eine Windows-Systemschrift; falls diese nicht geladen werden kann, wird ein Fehler angezeigt und das Spiel läuft weiter.

### Feedback
- Visuell: Trefferposen, Aufblitzen, Schadenszahlen, Münzanimation und HUD-Rückmeldung sind umgesetzt; weitere Effekte sind offen.
- Audio: Klick-, Angriffs-, Schritt- und Münzaufnahmesounds begleiten die jeweiligen Aktionen.
- Haptisch (falls relevant): Nicht relevant für aktuelle Windows-Basis

---

## 9. Art Direction
### Stil
- Pixel Art
- Standardboden und andere Kartenobjekte außer NPCs werden bilinear gefiltert, um Texturflimmern bei Bewegung zu reduzieren. Spieler und NPCs behalten ungefilterte Texturen; der Map-Editor verwendet dieselbe Darstellung in der Kartenansicht. Tilesheet-Ausschnitte der Umgebung werden als separate Texturen gecacht, damit die Filterung keine benachbarten Tiles einmischt.

### Referenzen
- Referenz 1: Secret of Evermore
- Referenz 2: Secret of Mana

### Farbpalette & Lesbarkeit
Warm/erdig

### Animation
- Spieler: Lauf- und Stillstandsanimationen in acht bzw. vier Richtungen sowie Angriffsanimationen in vier Richtungen; in `.anim`-Dateien konfiguriert.
- NPCs: Richtungsabhängige Idle-/Walk-Animationen oder statische Posen; optionale `hit`-Clips und `attack_down`, `attack_up`, `attack_left`, `attack_right`. Die aktive KI spielt vorhandene Angriffsclips einmal pro Schlag ab; Angriffsschatten werden separat gecached.
- NPCs und Spieler verwenden aus der Sprite-Silhouette erzeugte, weichgezeichnete Bodenschatten. Im Spiel werden sie unabhängig von Spritegröße und Animation nach ihrer gemeinsamen Bodenposition von oben nach unten gezeichnet. Bei gleicher Y-Position stehen NPCs in Kartenreihenfolge und der Spieler zuletzt. Andere Kartenobjekte bleiben in ihrer Kartenreihenfolge unter den Figuren. Auch im Editor erscheinen NPCs über anderen Kartenobjekten, nach Y-Position und bei gleicher Y-Position in Kartenreihenfolge; Auswahl und Löschen berücksichtigen diese Reihenfolge.
- VFX: Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf

---

## 10. Audio Direction
### Musik
- Stil: Atmosphärisch orchestral
- Dynamik (kampf-/explorationsabhängig): Nein, vorerst statisch

### Soundeffekte
- Die Soundeffekte verfolgen eine eigenständige, stilisierte 16-Bit-SNES-RPG-Klangästhetik, inspiriert von *Secret of Mana*, ohne Originalsamples zu übernehmen. Der gemeinsame Klickton begleitet Tastendrücke und Linksklicks in Hauptmenü, Spielstandauswahl, Einstellungen und Dialogues sowie das Öffnen der Einstellungen, NPC-Interaktionen und den Magie-Testeffekt. Der vorhandene Angriffseffekt ertönt beim Start jedes Spielerschlags und beim Gegnerschlag erst beim tatsächlichen Treffer und Anwenden des Schadens, auch bei Block oder bereits leeren HP; ein verfehlter oder unterbrochener Gegnerschlag bleibt stumm. Spieler- und Gegnersound haben separate Abspielinstanzen. Wiederholte Spielereingaben während einer laufenden Animation bleiben stumm. Beim tatsächlichen Laufen wird die leise Schrittaufnahme durchgehend wiederholt und beim Sprinten schneller abgespielt; im Stillstand, in Menüs und Dialogues stoppt sie. Der Map-Editor und native Windows-Dialoge gehören nicht zur Spieloberfläche.
- Soundeffekte liegen als unkomprimiertes PCM-WAV unter `Assets/Sounds/`: `UI/click.wav`, `Combat/attack.wav`, `Movement/footstep.wav` und `Items/coin_pickup.wav`. Der eigenständig synthetisierte Münzklang ertönt nur beim erfolgreichen Einsammeln eines Haufens. SFML lädt alle Effekte einmal; Klick-, Angriffs- und Münzeffekte werden bei erneuter Auslösung neu abgespielt. Die vorhandene Asset-Kopierregel übernimmt die Dateien in Debug und Release. Fehlt einer der Effekte oder ist er nicht ladbar, erscheint beim Start eine Fehlermeldung mit Asset-Pfad.

### Audio-Hinweise fürs Gameplay
Bewusst offen (Prototyp-Phase), Ergänzung im Entwicklungsverlauf

---

## 11. Technik & Architektur
### Engine/Framework
- SFML 3, C++20 (Custom Game Loop)
- Die unterstützte Build-Plattform ist Windows x64; die vcpkg-Abhängigkeiten verwenden das Triplet `x64-windows`.
- Ein MSBuild-Schritt installiert vor dem Kompilieren die im vcpkg-Manifest angegebenen Abhängigkeiten automatisch in `vcpkg_installed/`. Ein initialisiertes vcpkg und beim ersten Build eine Internetverbindung sind erforderlich; eine globale vcpkg-Integration ist nicht nötig.
- Beim Build werden die zur Konfiguration passenden SFML-Laufzeit-DLLs aus vcpkg neben die ausführbare Datei kopiert; so kann das Spiel direkt aus dem Build-Ausgabeverzeichnis gestartet werden. Das Spiel verwendet in allen Builds den EXE-Ordner als Arbeitsverzeichnis für Assets.
- Debug-Builds öffnen beim Start ein Konsolenfenster und leiten `stdout`/`stderr` dorthin um; Meldungen über `printf`/`fprintf` und die synchronisierten C++-Standardstreams werden dort ausgegeben. Zusätzlich protokolliert Debug die Auslösung von Trigger- und Magie-Events, Kartenladeversuche, -ergebnisse und Kartenwechsel sowie NPC-Bewegungen, die durch Hindernisse blockiert werden. Release-Builds bleiben ohne Konsolenfenster und ohne diese Info-Ausgaben.
- Debug-Builds erzeugen PDB-Debugsymbole; Release-Builds erzeugen keine PDB-Datei.

### Ziel-Performance
- FPS-Limit: Standardmäßig unbegrenzt; im Menü sind 60, 120 und 200 FPS wählbar. Bei aktiviertem VSync ist das Software-Limit ausgesetzt und die Bildrate richtet sich nach der Synchronisierung.
- Auflösung: Fenster und logische Basisauflösung starten mit 1280×960 (4:3); beim Ändern der Fenstergröße bleibt das Seitenverhältnis durch Letterboxing erhalten.
- Kameradistanz: Die Spielwelt wird mit dem Faktor 4:3 (etwa ein Drittel näher) gegenüber der bisherigen Ansicht dargestellt. HUD und Letterboxing bleiben davon unberührt.
- Hardware-Minimum: Aktueller Windows-PC mit einfacher Grafikkarte

### Speicher-/Ladeverhalten
- Spielstände: Neue Durchläufe erhalten je eine Datei `%LOCALAPPDATA%\MyRPG\Saves\save_<Nummer>.json` mit der Startkarte und Startposition. Die frühere `%LOCALAPPDATA%\MyRPG\savegame.json` bleibt als eigener Eintrag `Bisheriger Spielstand` verfügbar und kann wie die anderen Stände geladen, aktualisiert oder gelöscht werden. Das JSON-Objekt enthält `version` (1), `map` (Dateiname mit `.map` in `Assets\Maps`) und `x`/`y` (Weltkoordinaten). Benannte Stände enthalten zusätzlich `name` (UTF-8-Text); bisherige Dateien ohne dieses Feld bleiben ladbar und behalten ihre bisherigen Bezeichnungen. Neue Stände enthalten `playtime_seconds` (nichtnegative Sekunden einschließlich Sekundenbruchteilen) und `playtime_complete` (Boolean). Die Spielzeit zählt die unpausierte Spielzeit, auch bei Fokusverlust, und pausiert in Dialogues, Menüs, beim Map-Editor, während Warnungen und beim Übernachtungs-Fade. Beim Laden wird sie fortgesetzt; beim Überschreiben oder Erstellen wird die Zeit des laufenden Spiels gespeichert. Ältere Stände ohne Spielzeit zeigen `Spielzeit unbekannt`. Beim Laden dieser Stände wird die zuvor unbekannte Dauer nicht erfunden: danach gespeicherte Stände zeigen die seitdem erfasste Dauer ohne Zusatz und behalten `playtime_complete=false`. Ungültige Spielzeitangaben verhindern das Laden. Nach bestätigter Übernachtung kann ein beliebiger ausgewählter Stand nach Warnung überschrieben oder ein neuer Stand mit der aktuellen Karte und Position angelegt werden. Ein neuer Stand erhält den eingegebenen Speichernamen, ein überschriebener den Namen des laufenden Spiels; der gespeicherte Stand wird zum aktiven Stand. Sein Name gilt fortan für weitere Überschreibungen. Ein aus der Spielstandliste geladener Stand ersetzt das laufende Spiel erst nach erfolgreichem Laden; sein Name und seine Spielzeit werden übernommen. Wird der aktive Stand gelöscht, bleibt das laufende Spiel mit seinem Namen erhalten. Die Zieldatei wird erst nach erfolgreichem Schreiben der temporären Datei ersetzt. Löschen erfordert eine Bestätigung und betrifft nur die ausgewählte Datei. Nicht lesbare Stände bleiben in der Liste löschbar; Ladefehler lassen die Liste mit einer Fehlermeldung geöffnet. Blockiert beim Laden ein solider NPC die Spielerposition, wird er auf den Mittelpunkt eines anderen freien Felds seiner gespeicherten Walking Area gesetzt, auch wenn die Option ausgeschaltet ist. Mehrere blockierende NPCs erhalten nach Möglichkeit unterschiedliche freie Felder. Ohne geeignete Felder oder bei einem anderen Hindernis schlägt das Laden weiterhin mit einer Fehlermeldung fehl. Die NPC-Fehlermeldung nennt Kartenpfad und NPC-ID und unterscheidet fehlende Felder, blockierte Felder und konkurrierende NPCs. Die Karten- und Spielstandsdateien werden dadurch nicht verändert. Eine Triggerzone am Ladepunkt löst erst beim erneuten Betreten aus. Inventar, weitere Stats und Story-Fortschritt werden noch nicht gespeichert.
- Spielerwerte im Spielstand: `health` enthält den ganzzahligen Wert von 0 bis 50; fehlt das Feld in älteren Dateien, werden 50 HP geladen. `coins` enthält die nichtnegative ganzzahlige Münzanzahl; ältere Dateien ohne dieses Feld laden mit 0 Münzen. Ungültige Werte verhindern das Laden. Andere Stats bleiben ungespeichert.
- Einstellungen: `%LOCALAPPDATA%\MyRPG\settings.json`, JSON-Objekt mit `version` (1), `vsync` (Boolean), `fps_limit` (0 für unbegrenzt, sonst 60, 120 oder 200) und `show_fps` (Boolean). Ältere Dateien ohne `show_fps` verwenden `true`. `controller_enabled` (Boolean) und `controller_buttons` (Array mit zwölf eindeutigen SFML-Tastennummern oder -1 für unbelegt, in der Reihenfolge des Einstellungsmenüs) sind optional; beim Fehlen ist der Controller aus und alle Tasten sind unbelegt. `controller_axes` ist optional und enthält vier Einträge für Hoch, Runter, Links und Rechts: null oder ein Objekt mit SFML-Achsenindex `axis` und `direction` (-1 oder 1). Eine Richtung kann entweder eine Taste oder eine Achse individuell belegen. `controller_device` ist optional bzw. null für automatische Gerätewahl oder enthält `vendor_id`, `product_id`, `name` und `occurrence` (nullbasierte Reihenfolge identischer Geräte). Im Release-Build mit eingebautem Editor bleibt außerdem das optionale Boolean-Feld `map_editor_enabled` erhalten; es ist bei fehlender Angabe `false`. Bei fehlender Datei gelten die Standardwerte; jede Änderung wird gespeichert. Fehler beim Laden oder Speichern werden angezeigt; eine fehlerhafte oder nicht unterstützte Datei wird nicht überschrieben. Unbekannte Felder bleiben beim Speichern erhalten.
- Ladezeiten: Noch kein Ziel

### Daten-/Dateistruktur (modular)
- `main.cpp` enthält den Einstiegspunkt und die Spielschleife; Engine-Systeme liegen unter `src/engine/`, der Map-Editor unter `src/editor/`. Weitere Systeme wie Inventar und Skripte sind noch offen.
- Inhalte liegen getrennt nach Typen unter `Assets/`; Story-Skripte und eine Skript-Laufzeit sind noch nicht vorhanden.
- Asset-Ordner für Sprites: `Assets/Sprites/Characters/` und `Assets/Sprites/Environment/`
- Asset-Ordner für Soundeffekte: `Assets/Sounds/`, nach Verwendung unterteilt (`UI/`, `Combat/`, `Movement/`, `Items/`); kurze Effekte als PCM-WAV.
- Asset-Ordner für Animationen: `Assets/Animations/Characters/`; Animationen liegen getrennt vom Renderer als `.anim`-Dateien vor
- `Assets/screenshots/` enthält ausschließlich Bilder für das README und ist kein Game-Asset-Ordner. Der Ordner wird weder als Projektinhalt aufgenommen noch beim Build in das Ausgabeverzeichnis kopiert.
- `.anim`-Format Version 1 für einzelne Animationen: `ANIM 1`, `texture <spritePath>`, `frame_duration <seconds>` und eine `frame <x> <y> <width> <height>`-Zeile pro Spritesheet-Ausschnitt. Optional legt `scale <faktor>` einen positiven, endlichen visuellen Skalierungsfaktor fest; ohne Angabe gilt `1.0`. Die Anzahl und Reihenfolge der `frame`-Zeilen bestimmen die Animation; mindestens ein Frame ist erforderlich. Ein separates Anzahlfeld ist nicht nötig. Das Spiel lädt Animationen aus dem Asset-Ordner im Build-Ausgabeverzeichnis und cached sie während der Laufzeit. Nach Änderungen im Projekt die Dateien speichern, das Projekt erneut erstellen und das Spiel neu starten.
- Animationsformat Version 2: Eine Datei beginnt mit `ANIM 2` und enthält benannte Abschnitte `animation <name>`. Statt `_` ist in diesen Namen auch `-` zulässig; beide Schreibweisen bezeichnen denselben Abschnitt. Jeder Abschnitt enthält eigene `texture`, `frame_duration`, optionale `scale` und `frame`-Zeilen wie in Version 1; Namen dürfen nicht mehrfach vorkommen. Für normale NPCs sind `idle_down`, `idle_up`, `idle_left` und `idle_right` Pflicht; `walk_down`, `walk_up`, `walk_left` und `walk_right` sind optional. Stationäre Charaktere verwenden stattdessen ausschließlich `static` mit genau einem Frame und optional `hit`; Idle- und Walk-Abschnitte sind dann nicht erlaubt. Diese Charaktere laufen auch bei aktivierter Walking Area nicht und werden nicht angesprochen. `hit` ist auch für normale NPCs optional und wird pro Treffer einmal für `frame_duration × Frameanzahl` abgespielt; danach erscheint wieder die Grundpose. Idle-Texturen müssen dem auf der Karte platzierten Sprite entsprechen, Walk-Abschnitte dürfen andere Sheets verwenden. Alle angegebenen NPC-Texturen und Framegrenzen werden geprüft. Beim Laufen wird der Walk-Abschnitt der Richtung verwendet; fehlt er, bleibt die Idle-Animation dieser Richtung sichtbar. Beim Spieler sind die vier Idle- und vier geraden Walk-Abschnitte, `walk_northwest`, `walk_northeast`, `walk_southwest`, `walk_southeast` sowie die vier Richtungsabschnitte `attack_*`, `hit_*`, `block_*` und `kneel_*` Pflicht. Jeder `hit_*`- und `block_*`-Abschnitt enthält genau einen Frame; `kneel_*` wird einmal abgespielt und kann mehrere Frames enthalten.
- Asset-Ordner für Maps: `Assets/Maps/`
- NPC-Dialogues: `Assets/Dialogues/<Anzeigename>.json` ist eine UTF-8-JSON-Datei, deren `greeting`-Array mindestens einen nicht leeren Text enthält; jedes Arrayelement ist ein nacheinander angezeigter Absatz. Der Dateiname entspricht dem NPC-Anzeigenamen einschließlich Leerzeichen und Unicode-Zeichen; gleiche Namen teilen sich den Dialogue. Windows-Dateinamen dürfen insbesondere keine Zeichen `<>:"/\|?*` enthalten. Ohne Namen oder bei fehlender Datei gilt `...`. Nicht lesbare oder ungültige Dateien und unzulässige Dateinamen werden mit Fehlermeldung abgelehnt. `Karl Nickel.json` demonstriert zwei Absätze. Die Dateien werden beim Build mit den übrigen Assets kopiert und bei jedem Ansprechen neu geladen.
- Trigger-Dialogues: Das Ereignis `dialogue` lädt beim Betreten `Assets\Dialogues\<Trigger-ID>.json` neu. Das UTF-8-JSON-Objekt enthält ein nicht leeres `monologue`-Array aus nicht leeren Texten, beispielsweise `{"monologue":["Hier beginnt mein Abenteuer.","Was mich wohl erwartet?"]}`. Die Hauptfigur bleibt stehen, blickt zum Bildschirm (`Down`) und spricht die Absätze im vorhandenen Dialoguefenster ohne Namenszeile. Linksklick, `E`, Enter und Leertaste blättern weiter; nach dem letzten Absatz oder bei `Esc` wird die ursprüngliche Blickrichtung einschließlich diagonaler Richtungen wiederhergestellt. Wie bei NPC-Dialogues pausieren Bewegung, NPCs, Trigger, Effekte und Kartenwechsel. Nach Verlassen und erneutem Betreten kann der Monologue wieder auslösen. Fehlende, nicht lesbare oder ungültige Skripte werden angezeigt und auf stderr gemeldet; dabei bleibt die Blickrichtung unverändert. Bei überlappenden Zonen werden weitere Ereignisse erst nach Ende des Dialogues geprüft; ein bereits begonnener Kartenwechsel hat Vorrang.
- Dialogues im Map-Editor: Neben den drei Ereignis-Dropdowns steht für neue und bestehende Trigger `Dialogue (Monologue)` zur Verfügung; die Auswahl ersetzt das bisherige Ereignis, ohne Glow, Koordinaten oder Spawn-Optionen zu ändern. Es wird gefragt, ob die namensgleiche Dialoguedatei erstellt bzw. eine vorhandene Datei bearbeitet werden soll. Neue Dateien enthalten die beiden Standardabsätze aus dem Beispiel und werden ohne Überschreiben vorhandener Dateien angelegt. Windows öffnet die Datei über die Standard-App für `.json`; fehlt eine Zuordnung, wird ein Fehler angezeigt. `Dialoguedatei erstellen / bearbeiten` bleibt beim Dialogue-Trigger verfügbar. Nach Umbenennen wird dieselbe Aktion für die neue ID angeboten; die bisherige Datei wird nicht umbenannt oder gelöscht. Bei einem ausgewählten NPC bietet das Eigenschaftenmenü ebenfalls `Dialoguedatei erstellen / bearbeiten` für `Assets/Dialogues/<Anzeigename>.json` an; neue Dateien erhalten ein `greeting`-Array, bestehende werden geöffnet. Dafür muss ein gültiger NPC-Anzeigename gesetzt sein. Gleichnamige Trigger in verschiedenen Karten bzw. NPCs mit gleichem Anzeigenamen teilen sich jeweils eine Datei. Dialoguedateien liegen wie Karten im EXE-Ordner; fertige Inhalte müssen manuell in den Projektordner übernommen werden. Der Build kopiert sie mit den übrigen Assets. Dialogue-Trigger funktionieren auch ohne Editor und im Release; Debug-Markierungen bleiben Debug vorbehalten.
- Asset-Ordner für UI-Grafiken: `Assets/UI/`; `title_screen.png` ist ein vorläufiges Titelbild mit 1024×768 Pixeln, das auf die Basisauflösung skaliert wird. Schaltflächen werden separat gezeichnet.
- Asset-Ordner für Shader: `Assets/Shaders/`, unterteilt nach Verwendung (`Effects/` für Magie, `Weather/` für Wetter und `Combat/` für Kampfanzeigen; später z. B. `PostProcess/` für Unschärfe). Shader werden beim Build wie alle Assets ins Ausgabeverzeichnis kopiert.
- Schadenszahlen-Rendering: `DamageNumbers.h` verwaltet zeitlich begrenzte Instanzen und wählt für jede eine zufällige seitliche Flugweite unabhängig vom Gameplay-Zufall; `DamageNumberRenderer.h` berechnet die horizontale Bewegung und skaliert und bündelt sichtbare Ziffern in einem wiederverwendeten Dreiecks-Vertexpuffer und einem einzigen Zeichenaufruf. Nach Erzeugen des Render-Kontexts wird einmalig aus der vorhandenen Windows-Menüschrift ein roter Ziffernatlas (0–9, fett, mit Kontur) erzeugt. Es entstehen keine Schrift-, RenderTexture- oder Shader-Instanzen pro Treffer. `Assets/Shaders/Combat/damage_numbers.vert` übernimmt die vertikale Sprungbewegung und das Ausblenden; `damage_numbers.frag` liest den Atlas. Die Vertex-Alpha-Komponente transportiert die verbleibende Lebensdauer, sodass keine Shader-Uniform pro Zahl nötig ist. Abgelaufene Anzeigen werden entfernt, außerhalb des sichtbaren Bereichs liegende Zahlen nicht in den Batch aufgenommen. Fehlende Shader-Unterstützung, Shader-Ladefehler, Schrift- oder Atlasfehler werden auf stderr gemeldet; die Anzeige wird dann nicht gezeichnet, Schaden bleibt unverändert.
- Wetter: `Weather.h` verwaltet den aktuellen Zustand, `WeatherRenderer.h` zeichnet Wetter normalerweise als bildschirmfüllendes transparentes Shader-Overlay über der Spielwelt und unter der UI und dem Karten-Fade. Bei `rain` ziehen zusätzlich zu den in Weltkoordinaten verankerten Regentropfen weiche, ebenfalls weltverankerte Wolkenschatten über Boden, Objekte und Spielfigur; sie verdunkeln auch Magieeffekte, aber nicht UI oder Karten-Fade. Der Effekt `heat` ist eine Ausnahme: Die gesamte Spielwelt einschließlich Sprites, Spieler und Magieeffekten wird zunächst in eine Szenentextur gezeichnet und anschließend durch den Hitze-Shader verzerrt; UI und Karten-Fade bleiben unverzerrt. Das animierte Verzerrungsmuster ist in Weltkoordinaten verankert und bewegt sich mit der Welt einschließlich Kamera-Shake; die Kamerabewegung beschleunigt seine Animation relativ zur Umgebung nicht. Alle `.frag`-Dateien unter `Assets/Shaders/Weather/` werden beim Start automatisch erkannt; ihr Dateiname ohne Endung ist die Effekt-ID (z. B. `rain.frag` → `rain`). Der gemeinsame Vertex-Shader `weather.vert` und alle gefundenen Fragment-Shader werden nach Erzeugen des SFML-Render-Kontexts vorgeladen. Neue Overlay-Wettereffekte benötigen keinen Engine-Codeeintrag und sind nach dem nächsten Build und Spielstart verfügbar. `none` bleibt für das Ausschalten reserviert. Die Spielzeit steuert die Animation; bei Pause steht sie still. Bei nicht unterstützten oder fehlerhaften Shadern oder fehlgeschlagener Szenentextur wird der Fehler auf stderr gemeldet und der Effekt nicht gezeichnet.
- Magieeffekte: `MagicEffects.h` verwaltet auslöserunabhängig zeitlich begrenzte Effektinstanzen; `MagicRenderer.h` zeichnet sie. `StartMagicEffect` kann auch von zukünftigen Cutscenes oder anderen Systemen aufgerufen werden. Alle Effekte werden automatisch aus `Assets/Shaders/Effects/magic_<name>.frag` erkannt und nach dem Erzeugen des SFML-Render-Kontexts beim Start vorgeladen. Sie verwenden den gemeinsamen Vertex-Shader `magic_effect.vert`, additives Blending und die Uniform `progress`. In `magic_effects.cfg` definiert jede Zeile eine Effekt-ID und positive Quadgröße, gefolgt von optional `screen_shake=0|1` und `mode=world|screen` in beliebiger Reihenfolge. Ohne Option gelten `screen_shake=0` und `mode=world`; nicht aufgeführte Effekte verwenden zusätzlich 224 Pixel. `mode=world` zeichnet das quadratische Quad an der Weltposition; `mode=screen` ignoriert Position und Quadgröße und zeichnet bildschirmfest über den gesamten sichtbaren Spielbereich, unter Wetter, UI und Karten-Fade. Bildschirm-Shader erhalten zusätzlich `resolution` als Größe des Spielbereichs und müssen diese Uniform verwenden; Letterbox-Balken bleiben frei. Die Effekte benötigen keine Textur-Assets und sind keine Gameplay-Zauber. Lässt sich ein Shader nicht laden, wird dieser Effekt nicht gezeichnet und eine Meldung auf stderr ausgegeben. Beim erfolgreichen Kartenwechsel werden aktive Effekte und der Kamera-Shake entfernt.
- Hitze-Glow: Der `heat`-Shader legt zusätzlich zur Verzerrung einen dezenten warmen Schimmer über die gesamte Spielwelt und verstärkt ihn weich um helle Bildbereiche. UI und Karten-Fade bleiben davon unberührt; das Glühen gilt nur bei aktivem Heat-Wetter und entfällt bei nicht verfügbarem Shader oder fehlgeschlagener Szenentextur.
- Schnee: `snow.frag` zeichnet weltverankerte, langsam fallende Schneeflocken in zwei Ebenen sowie dieselben weichen, weltverankerten Wolkenschatten wie bei Regen. Das Shader-Overlay liegt über der Spielwelt und Magie, aber unter Schadenszahlen, UI und Karten-Fade. Die Schnee-Testzone `weather_snow` liegt auf Town1 bei x=800, y=480 und ist 64x64 Pixel groß.
- Kamera-Shake: Das Map-Event `screen_shake` löst beim Betreten der Triggerzone unabhängig von Magie einen kurzen, abklingenden Shake mit Stärke 8 Pixel und Dauer 0,32 Sekunden aus. Magieeffekte können denselben Shake über `screen_shake=1` in `magic_effects.cfg` auslösen. Nach Verlassen und erneutem Betreten wird er erneut gestartet; während einer Pause steht er still. Timing und Offset liegen auf der CPU und werden im Rendering auf die Spielwelt, das weltverankerte Hitzeverzerrungsmuster sowie Regentropfen, Schneeflocken und Wolkenschatten angewandt; andere Wetter-Overlays und UI bleiben bildschirmfest. Die Testzone `screen_shake_test` liegt auf Town1 bei x=1248, y=672 und ist 64x64 Pixel groß.
- Map-Events `magic_<name>` starten den gleichnamigen, vorhandenen Effekt beim Betreten an der Spielerposition; nach Verlassen und erneutem Betreten kann er erneut auslösen. Ob ein Effekt zusätzlich den Kamera-Shake auslöst, wird pro Effekt über `screen_shake=0|1` in `magic_effects.cfg` festgelegt. Town1 enthält 64x64-Magiezonen bei y=672, ab x=352; die Zone `magic_screen_test` bei x=1376, y=672 demonstriert den bildschirmfüllenden Modus.
- Sprite-Standardgröße: `64x64` Pixel (einheitliches Basisraster)
- Wald-Spritesheet: `Assets/Sprites/Environment/Forest1/Forest1.png` ist das zur aktuellen `forest1.map` exportierte Sheet mit 2688×1920 Pixeln; die Tile-Koordinaten der Karte beziehen sich auf dieses Sheet. Die importierten Wand-Viertelfelder wurden gegenüber den Exportkoordinaten um je ein Feld nach links und oben korrigiert, damit sie zu den zentrierten Karten-Sprites passen.
- TrainingDummy-Sprite: `Assets/Sprites/Characters/TrainingDummy1.png` ist ein 256×128-Sheet mit zwei 128×128-Frames nebeneinander. `Assets/Animations/Characters/TrainingDummy1.anim` definiert Frame 1 als `static` und Frame 2 als `hit` (0,2 Sekunden); beide werden auf 64×64 Welteinheiten skaliert. Auswahl und Platzierungsvorschau zeigen ausschließlich Frame 1. Nach dem Platzieren sind `Unendlich leben`, `Passiv` und `Enemy` aktiv; alle drei Werte lassen sich am ausgewählten NPC im Eigenschaftenpanel unabhängig ändern und mit der Karte speichern.
- Spieler-Sprite: `Assets/Sprites/Characters/player.png` enthält Lauf-, Stillstands-, Schlag-, Treffer-, Block- und Knien-Posen. `Assets/Animations/Characters/player.anim` legt für alle Richtungen Frames, Dauer und Skalierung fest.
- Das Spieler-Sheet ist `1024x2048` Pixel groß und verwendet `128x128`-Frames. Die vier linken Spalten behalten in den ersten 16 Reihen ihre bisherigen Koordinaten für Lauf-, Stillstands-, diagonale Lauf- und Schlaganimationen. Die vier zusätzlichen Spalten rechts enthalten in Reihe 1 Trefferposen, in Reihe 2 Blockposen und in Reihe 3 die vier Knien-Posen; die Richtungszuordnung wird in `player.anim` festgelegt. Lauf- und Stillstandsanimationen laufen in Schleife, Schläge und Knien-Posen einmalig. Beim Aufheben von Münz-Loot kniet der Spieler für die Dauer des passenden `kneel_*`-Clips in Blickrichtung; die Clips bleiben auch für spätere Storyanimationen verfügbar. Der gesamte Frame wird auf die Spielergröße (standardmäßig 64 Pixel Höhe) skaliert und anschließend mit dem `scale`-Faktor der Animation multipliziert. Die Skalierung ändert die Kollisionsgröße nicht.
- Spielerschatten: Der aktuelle Animationsframe wird als einfarbig graue, halbtransparente Maske mit leicht weichgezeichneten Rändern an seiner untersten sichtbaren Stelle vertikal gespiegelt und auf 40 % Höhe gestaucht unter der Figur gezeichnet. Die Sprite-Transparenz bildet die Grundlage der Maske; Kamera-Shake und Wettereinflüsse wirken wie auf die übrige Spielwelt. Separate Schatten-Assets sind nicht nötig.
- Bei Stillstand wird die zugehörige Stillstandsanimation der letzten Blickrichtung abgespielt; für diagonale Blickrichtungen wird die linke bzw. rechte Stillstandsanimation verwendet. Gegenläufige Eingaben heben sich auf; bei Kollisionen bestimmt die tatsächliche Bewegung die Laufrichtung.
- NPCs: Für ein Sprite `Assets/Sprites/Characters/NPC_<name>.png` definiert die Datei `Assets/Animations/Characters/NPC_<name>.anim` die Animationen aller Richtungen; die Zuordnung erfolgt anhand des Sprite-Dateinamens ohne Endung. `NPC_Trader1.png` hat ein 512x1024-Sheet mit vier 128x128-Frames je Richtung und Zustand. Im Editor wählt man das vollständige Sprite aus der Kategorie `NPCs`; dabei wird der Objekttyp `npc` als Platzierungsvorgabe eingestellt. In der Sprite-Liste und Platzierungsvorschau erscheint der erste Frame von `idle_down`, sofern eine gültige Animationsdefinition vorliegt. Mit `Solid` wird die Kollision festgelegt. Nach dem Platzieren kann im Auswahlmodus für jeden NPC ein optionaler Anzeigename mit bis zu 32 Unicode-Zeichen einschließlich Leerzeichen festgelegt werden; ein leerer Name blendet die Namenszeile aus. NPCs stehen zunächst nach vorne und animieren während der Spielzeit. `E` unterbricht einen Lauf und richtet den NPC zum Spieler; seine Blickrichtung bleibt bis zur nächsten Bewegung oder zum nächsten Ansprechen erhalten. Ohne Animation oder mit expliziter `tile=`-Auswahl bleibt das Sprite statisch, kann sich aber bei aktivierter Walking Area bewegen. Fehlt eine namensgleiche Dialoguedatei, verwenden NPCs den Standarddialogue `...`.
- Walking Area: Im Auswahlmodus kann für jeden NPC die Option aktiviert und über `Flaeche bearbeiten` das 64-Pixel-Raster feldweise per Klick markiert oder wieder entfernt werden; `Esc` beendet die Bearbeitung. Die Markierung bleibt auch bei ausgeschalteter Option erhalten. Das Rasterfeld mit der NPC-Startposition muss markiert sein. Nach einer Anfangspause und anschließend jeweils 2 bis 4 Sekunden Stillstand läuft der NPC mit 90 Welteinheiten pro Sekunde zu einem zufällig gewählten, seitlich angrenzenden markierten Feldmittelpunkt. Er bewegt sich nur innerhalb der zusammenhängenden markierten Felder; falls seine Startposition nicht mittig liegt, läuft er zunächst zum Mittelpunkt seines Startfelds. Hindernisse mit `solid=1` und der Spieler blockieren ihn; bei einer Blockade hält er an und versucht es nach einer Pause erneut. Beim Dialogue, Editor und Kartenübergang pausiert die Bewegung. Ohne aktivierte Option oder ohne markiertes Startfeld bleibt der NPC wie bisher stehen. Ein Typwechsel entfernt die Walking Area erst nach Bestätigung.
- Wandbereiche: Der Editor-Modus `Wand (B)` zeigt ein 32×32-Raster und markiert oder entfernt per Klick oder Ziehen Viertel der 64×64-Felder. Ein Pinselstrich fügt Felder hinzu, wenn er auf einem leeren Feld beginnt, und entfernt sie, wenn er auf einem markierten Feld beginnt; bereits passende Felder bleiben unverändert. Die rot markierten Viertelfelder sind unabhängig von Sprites und Objekten, bleiben im Editor sichtbar und blockieren Spieler und NPCs anhand ihrer Hitbox auch im Release-Build; im Spiel werden sie nicht gezeichnet. Randberührung allein blockiert nicht. Auch die Prüfung von Spielständen und Editor-Zielpositionen berücksichtigt sie.
- Map-Format: textbasiert, eine Datei pro Map (z. B. `Town1.map`)
- Zeilenformat: `MAP`, `GROUND`, `WEATHER`, `WALL_CELLS`, `WALL_QUARTER_CELLS`, `OBJECT`, `TRIGGER`; `GROUND <spritePath> [tile=<x>,<y>,<breite>,<höhe>]` füllt den sichtbaren Kartenbereich mit dem ganzen Sprite oder dem optionalen Texturausschnitt als 64×64-Standardboden. Ungültige oder mehrfache Tile-Angaben verhindern das Laden; ein außerhalb der Textur liegender Ausschnitt wird gemeldet und als grüner Ersatzboden angezeigt.
- `WALL_QUARTER_CELLS <x>,<y>[;<x>,<y>...]` speichert optionale Wand-Viertelfelder als ganzzahlige 32-Pixel-Rasterindizes von -2000000 bis 2000001, maximal 16384 unterschiedliche Felder. Die bisherige Direktive `WALL_CELLS` bleibt mit ihren 64-Pixel-Indizes von -1000000 bis 1000000 und maximal 4096 Feldern lesbar; jedes alte Feld entspricht vier Viertelfeldern. Unveränderte Zeilen bleiben beim Speichern erhalten, bei Änderung der Wandbereiche wird das neue Format geschrieben. Ungültige, mehrfache oder kombinierte Wanddirektiven verhindern das Laden; ohne Direktive gibt es keine Wandfelder.
- Standardboden im Editor: Ein Sprite und optional ein einzelnes Tile in der Sheet-Ansicht auswählen, dann unter `Karte → Eigenschaften` die Auswahl als Boden setzen. Ohne Tile wird das ganze Sprite verwendet; eine Mehrfachauswahl wird mit einer Fehlermeldung abgelehnt. Sprite und Ausschnitt werden in der Karte gespeichert.
- Map-Editor: Bei eingebautem Editor ist der EXE-Ordner das Arbeitsverzeichnis; Karten werden ausschließlich in dessen `Assets/Maps` bearbeitet. Vor dem ersten Überschreiben einer bestehenden Karte wird automatisch `<dateiname>.map.original.bak` angelegt und nicht automatisch gelöscht oder ersetzt; beim Öffnen des Editors erscheint dazu kein Hinweisdialogue. Build und Bereinigung können Arbeitskopien und Sicherungen gefährden; die Übernahme ins Projekt erfolgt manuell. Escape außerhalb einer laufenden Positionsauswahl oder eines Dialogues und das Schließen des Editorfensters fragen vor dem Beenden; bei ungespeicherten Änderungen wird das Verwerfen gesondert bestätigt. Sprite-PNGs werden rekursiv aus `Assets/Sprites` als aufklappbarer Ordnerbaum aufgelistet; `Environment` und seine Unterordner sind zunächst geöffnet. Der Ordner `Assets/Sprites/Characters` erscheint im Editor als eigene Kategorie `NPCs` und zeigt direkt darin liegende PNGs mit dem Präfix `NPC_` sowie `TrainingDummy1.png`; Spielersprites und Unterordner bleiben ausgeblendet. Andere und neu hinzukommende Ordner werden weiterhin automatisch erkannt. Die Asset-Dateien selbst bleiben unverändert und für das Spiel verfügbar. Die Sheet-Ansicht (Button "Sheet-Ansicht (G)") öffnet ein eigenes, verschiebbares Fenster mit dem gewählten Sprite in Rasteransicht; die Rasterzelle (Standard 16 px, einstellbar per -/+ und Voreinstellungen 8/16/32/64/128) wird auf 64 px Spielgröße skaliert. Ein Klick wählt ein Tile als Pinsel, Ziehen aus dem Sheet-Fenster auf die Karte im Editorfenster setzt es. Im Sheet-Fenster bewegen WASD/Pfeiltasten und die mittlere Maustaste die Ansicht (wie bei der Karte), das Mausrad zoomt um den Mauszeiger. Ein Sprite ohne gewähltes Tile wird als vollständiges Bild behandelt. Beim Öffnen des Editors ist zunächst kein Sprite ausgewählt. Erst ein Klick auf ein Sprite im Browser wählt es aus und zeigt es als halbtransparente Vorschau am Mauszeiger; ein Klick auf die Karte platziert ein Exemplar, Ziehen mit gedrückter linker Maustaste kann mehrere Exemplare entlang des Weges setzen. Kartengrenzen sind nicht festgelegt. Im Trigger-Modus können Zonen erstellt, verschoben, durch Ziehen ihrer Seiten und Ecken in der Größe verändert und gelöscht sowie Glow und ein Ereignis zugewiesen werden. Die gegenüberliegende Seite bleibt beim Vergrößern oder Verkleinern fest; die Mindestgröße beträgt eine Welteinheit pro Richtung. Mit gedrückter Umschalttaste kann die ausgewählte Zone auch am Rand verschoben werden. Das Eigenschaftenmenü bietet drei getrennte scrollbare Dropdowns für Kartenwechsel aus `Assets/Maps`, Magie- und Screen-Shake-Ereignisse sowie Wetterereignisse und eine Glow-Checkbox mit Erklärung. Eine Auswahl ersetzt das bisherige Ereignis; vorhandene Spawn- und weitere Triggeroptionen bleiben erhalten. Bei einem Kartenwechsel öffnet `Zielposition auf Karte waehlen` eine nicht bearbeitbare Vorschau der Zielkarte; Klick setzt die Zielposition, Escape bricht ab. WASD/Pfeile und Mitteltaste verschieben die Ansicht, das Mausrad zoomt. Bei Hindernissen oder aktiven Triggern an der Zielposition erscheint eine Warnung. Ist die Zielkarte die gerade bearbeitete Karte, zeigt die Vorschau deren ungespeicherten Stand. Beim Speichern werden die Koordinaten als `spawn_x` und `spawn_y` im Quelltrigger abgelegt; ohne Angaben gilt `(0, 0)`.
- Sheet-Mehrfachauswahl: `Umschalt` und Ziehen in der Sheet-Ansicht wählen einen rechteckigen Bereich von höchstens 4096 Rasterzellen; ein einzelner Klick wählt weiterhin ein Tile. Die Auswahl wird per Kartenklick oder Ziehen aus dem Sheet platziert, wobei der Mauszeiger das linke obere Tile verankert. Jede Zelle, auch eine angeschnittene Randzelle, wird als einzelnes 64×64-Objekt mit der aktuellen Typ- und Solid-Vorgabe angelegt und bleibt unabhängig bearbeitbar. Die Vorschau zeigt dieselbe Anordnung; beim Ziehen auf der Karte wird eine Mehrfachauswahl nicht wiederholt gestempelt. Das bestehende Kartenformat und die Einzel-Tile-Kollision bleiben unverändert.
- Das Speichern einer Karte setzt keine hypothetische Spielerposition auf NPC-Positionen voraus; auch stationäre solide NPCs ohne Walking Area sind erlaubt. Beim Laden eines Spielstands wird weiterhin die tatsächlich gespeicherte Spielerposition auf Kollisionen geprüft.
- Triggernamen: Ausgewählte Trigger können im Eigenschaftenmenü über `Umbenennen` bearbeitet werden. Der Name ist die eindeutige Trigger-ID in der Map-Datei und darf nur ASCII-Buchstaben, Ziffern, `_` und `-` enthalten; leere oder bereits vergebene IDs werden abgelehnt. IDs bereits gespeicherter, zwischenzeitlich gelöschter oder umbenannter Trigger bleiben bis zum Speichern reserviert. Ereignis, Koordinaten und weitere Optionen bleiben beim Umbenennen erhalten.
- `WEATHER none|<shaderName>` legt optional das Standardwetter fest; `<shaderName>` entspricht dem Dateinamen ohne `.frag` eines automatisch erkannten Wetter-Shaders. Ohne Angabe gilt `none`. Ungültige oder mehrfache Angaben verhindern das Laden. Beim erfolgreichen Kartenwechsel gilt das Standardwetter der Zielkarte; bei fehlgeschlagenem Wechsel bleibt das aktuelle Wetter erhalten. `weather_<shaderName>` schaltet beim Betreten einer Triggerzone auf den gleichnamigen Effekt, `weather_none` schaltet ihn aus. Wetter-Shader werden aus `Assets/Shaders/Weather/` beim Start erkannt. Town1 hat fünf Wetterzonen für Regen, Nebel, Ausschalten, Hitze und Schnee.
- `OBJECT <id> <type> <x> <y> <spritePath> solid=<0|1> [tile=<x>,<y>,<breite>,<höhe>] [name=<kodierterName>] [walking_area=0|1] [walk_cells=<x>,<y>[;<x>,<y>...]] [health=<positiveGanzzahl>] [infinite_health=0|1] [passive=0|1] [enemy=0|1] [savepoint=0|1]`: `scenery` bezeichnet Dekoration und `ground` einzelne Bodenobjekte; beide Typen rasten im Editor beim Platzieren und Verschieben auf das 64-Pixel-Raster ein. Der frühere Typ `untergrund` bleibt lesbar; neue oder geänderte Bodenobjekte speichert der Editor als `ground`, unveränderte Zeilen bleiben erhalten. `wall` und `npc` sind frei positionierbar. Der Typ legt keine Kollision fest: `solid=1` blockiert den Spieler, `solid=0` nicht. Flags werden ausschließlich als `key=value` geschrieben. Das optionale `tile=` wählt einen Ausschnitt (Texturpixel) aus einem Spritesheet; er wird wie ein ganzes Sprite auf 64x64 Welteinheiten skaliert. Ohne `tile=` gilt die ganze Textur. `name=` speichert den optionalen NPC-Anzeigenamen in UTF-8; Bytes außerhalb von ASCII-Buchstaben, Ziffern, `_`, `-` und `.` werden als `%HH` kodiert (z. B. `name=Alter%20H%C3%A4ndler`). Ohne Namen bleibt die Anzeige leer. Die optionalen Angaben dürfen in beliebiger Reihenfolge stehen. `walking_area` und `walk_cells` gelten nur für NPCs; ohne `walking_area` ist die Option aus. Die Zellkoordinaten sind ganzzahlige Rasterindizes mit Ursprung (0, 0), auch negative Werte sind möglich; die Feldmitte liegt bei `(64*x+32, 64*y+32)`. Maximal 4096 unterschiedliche Felder mit Indizes von -1000000 bis 1000000 sind erlaubt. Ungültige oder mehrfache Walking-Angaben verhindern das Laden. `health`, `infinite_health`, `passive` und `enemy` gelten ausschließlich für NPCs und dürfen jeweils nur einmal angegeben werden. Ohne Angaben gelten 100 HP, endliches Leben, Passivität und `enemy=0`; beim TrainingDummy sind unendliches Leben und `enemy=1` die Asset-Vorgaben, bei `enemy_bandit_1` dagegen `passive=0` und `enemy=1`. Ungültige oder mehrfache Enemy-Flags verhindern das Laden. `savepoint` gilt nur für NPCs, ist standardmäßig 0 und kann im Eigenschaftenpanel aktiviert werden; ungültige oder mehrfache Angaben verhindern das Laden. Explizite Flags überschreiben diese Vorgaben. Ungültige, mehrfache oder nicht positive HP-Angaben verhindern das Laden.
- `TRIGGER <id> <x> <y> <width> <height> <eventName> [glow=0|1] [spawn_x=<x> spawn_y=<y>]`: `none` als Ereignisname löst beim Betreten nichts aus. In allen drei Editor-Dropdowns entfernt „Kein Ereignis“ das gesamte bisherige Ereignis, da pro Trigger höchstens eines gespeichert wird; Glow und weitere Optionen bleiben erhalten. `weather_none` schaltet dagegen das Wetter aus. Mit `glow=1` leuchtet die Zone sichtbar (pulsierender Glow-Fragment-Shader, additiv, auch im Release-Build; ohne Shader-Unterstützung Fallback auf ein einfaches Rechteck). Standard ist 0.
- Kartenwechsel: `Load_<dateiname>` lädt `Assets/Maps/<dateiname>.map` ohne Registrierung im Code. Der Dateiname ohne Endung darf keine Leerzeichen oder Pfadtrennzeichen enthalten. Die vorhandene `MAP`-ID muss nicht dem Dateinamen entsprechen. Die optionale Zielposition wird pro Trigger durch beide Angaben `spawn_x` und `spawn_y` festgelegt; ohne Angaben gilt `(0, 0)`. Bei fehlender oder ungültiger Zielkarte bleibt die aktuelle Karte aktiv und der Fehler wird auf stderr gemeldet. Die Startkarte bleibt separat in der Engine festgelegt.
- Neue Spiele beginnen auf `Assets/Maps/Town1.map` bei `(1152, 576)`. Der südliche Pfad führt zur neuen Karte `Assets/Maps/forest1.map` und setzt den Spieler bei `(2368, 128)` an deren Nordeingang ab; der Rückweg setzt ihn auf Town1 bei `(960, 1280)` ab. Die frühere Waldkarte wurde entfernt. Bestehende Spielstände behalten ihre gespeicherte Karte und Position; Spielstände auf entfernten Karten können nicht geladen werden.
- Abweichende Bodenkacheln werden als `OBJECT` vom Typ `ground` eingetragen; weitere Map-Objekte und Trigger bleiben separat
- Map-Objektkategorie `ground`: Bodenflächen (z. B. Gras); Kollision wird unabhängig vom Typ über `solid` festgelegt.

---

## 12. Produktion & Scope
### Must / Should / Could
- **Must:** Gegner-KI erweitern sowie Spieler-Tod und Respawn ergänzen.
- **Should:** Inventar, Gegenstände und Progressionssysteme entwickeln.
- **Could:** Quests, Dialogoptionen, Skript-/Cutscene-Unterstützung und zusätzliche Spielinhalte ergänzen.

### Meilensteine
- Aktueller Stand: Spielbarer Prototyp mit Karten, Kollisionen, Editor, Savepoints, Dialogues, Nahkampf, aktiver Gegner-KI, Spieler-HP, Münzen und Effekten.
- Weitere Meilensteine und Inhalte werden auf dem Entwicklungsweg ergänzt.

### Risiken
- Technik: Die Architektur wächst weiterhin aus zentralen Dateien und muss mit neuen Systemen modular gehalten werden.
- Zeit: Scope kann schnell wachsen, wenn mehrere Systeme parallel starten.
- Content: Narrative und Spielinhalte sind noch in Entwicklung; Hintergrundmusik ist noch nicht implementiert.

---

## 13. QA & Erfolgskriterien
### Testfokus
- Gameplay: Bewegungsverhalten inkl. diagonaler Normalisierung
- Bugs: Input-Verarbeitung und Timer-Loop
- Performance: Stabilität bei ~60 FPS
- UX: Direktes Input-Feedback

### KPI/Erfolgskriterien
- Flüssige Steuerung
- Stabiler Loop ohne Frame-abhängige Bewegung
- Korrekte Input-Reaktion (WASD + Pfeiltasten)
- Keine Richtungsbevorzugung bei diagonalem Input

---

## 14. Entscheidungslog (Decision Log)
Historische Entscheidungen dokumentieren den jeweiligen damaligen Stand und können durch spätere Änderungen überholt sein. Maßgeblich für den aktuellen Stand sind die übrigen Abschnitte dieses Dokuments.

| Datum | Entscheidung | Grund | Auswirkung |
|------|---------------|-------|------------|
| 10.12.2026 | Waldkarte, ihre Übergänge und einzelne Wald-Sprites entfernen | Die Gegend wird später neu gestaltet | Town1 bleibt Startkarte; die allgemeine Kartenwechseltechnik bleibt erhalten |
| 10.11.2026 | Win32 + C++17 als Basis | Schlankes, kontrolliertes Grundgerüst | Direkte Kontrolle über Loop/Event-Handling |
| 10.11.2026 | Delta-Time-basierte Bewegung | Framerate-unabhängiges Verhalten | Konsistente Bewegung auf verschiedenen Systemen |
| 10.11.2026 | Modulare Zielstruktur für Systeme/Assets | Bessere Erweiterbarkeit und Wartbarkeit | Spätere Aufteilung in getrennte Engine-/Content-Module |
| 10.11.2026 | Map-Dateien pro Level (`Assets/Maps/*.map`) mit `OBJECT`- und `TRIGGER`-Einträgen | Weltinhalte und Trigger sollen datengetrieben statt hartkodiert sein | Testmap `0001_TestMap` kann Objekte platzieren und Bereichs-Events auslösen |
| 10.11.2026 | Map-Direktive `GROUND` für gekachelten Standardboden; abweichende Kacheln bleiben `OBJECT untergrund` | Wiederholte Bodeneinträge sparen und Kartenflächen automatisch füllen | Testmap und Forest-Map definieren je eine Standard-Bodentextur |
| 10.11.2026 | Neue Objektkategorie `untergrund` für Boden-Sprites (z. B. `basic_grass.png`) | Bodenflächen sollen als eigene Layer-Kategorie ohne Kollision pflegbar sein | Maps können kleinen Grasboden-Bereich datengetrieben definieren (`solid=0`) |
| 10.11.2026 | Forest-Biome als eigener Asset-Unterordner (`Assets/Sprites/Environment/Forest/`) mit 64x64-Sprites | Modulare Erweiterbarkeit und klare Trennung pro Content-Thema | Neue Waldkarte kann eigenständig mit eigener Sprite-Familie gestaltet und gepflegt werden |
| 10.11.2026 | Trigger-Events `Load_*` starten Mapwechsel mit kurzem Fade-to-Black | Kartenübergänge sollen klar lesbar und visuell weicher sein | Startmap kann per Trigger zur Forest-Map wechseln; Rendering zeichnet dynamisches Dunkel-Overlay während Transition |
| 11.11.2026 | Spieler-Spritesheet `jump_man.png` mit 23 Animationsposen | Die Hauptfigur erhält eine vollständige Bewegungsanimation; das Schachbrett des Sheets dient nicht als Spielhintergrund | Das Rendering entfernt den grauen Hintergrund, schneidet die Posen aus und spielt sie bei Bewegung pixelgenau in einer Schleife ab |
| 11.11.2026 | Animationsdaten in versionierten `.anim`-Dateien statt im Renderer | Frames und Wiedergabeparameter sollen unabhängig von Engine-Code erweiterbar sein | `player_walk.anim` liefert Sheet-Pfad, Framedauer und Frame-Rechtecke an den Renderer |
| 11.11.2026 | Schachbretthintergrund aus `jump_man.png` entfernt und als PNG-Transparenz gespeichert | Sprite-Assets sollen ohne Laufzeit-Farbfilter direkt verwendbar sein | Der Renderer lädt die Textur mit transparentem Hintergrund direkt aus der PNG |
| 13.11.2026 | HeroFox-Lauf-Spritesheets auf 4x4 Frames à `64x64` Pixel normiert und Figurengrößen angeglichen | Einheitliches Basisraster und konsistente Figurengröße in allen Laufrichtungen | Die drei HeroFox-Sheets verwenden direkt passende 64x64-Framebereiche |
| 13.11.2026 | Acht HeroFox-Lauf-Sheets ersetzen `jump_man.png` als Spieleranimation | Bewegungen sollen in allen acht Richtungen dargestellt werden | Separate Animationsdateien nutzen die tatsächlichen 128x128-Framebereiche der vorhandenen Sheets |
| 13.11.2026 | Sieben Magieeffekte als GPU-Shader unter `Assets/Shaders/Effects/`, je eine Testzone auf der Testmap | Grundlage für erweiterbare GPU-Effekte (später Wetter, Unschärfe) in eigenem Shader-Ordner | Effektlogik/Timing bleibt auf der CPU, Darstellung läuft im Fragment-Shader |
| 15.11.2026 | Lightning löst einen kurzen Kamera-Shake aus | Ein sichtbarer Impakt-Test für kamerabezogene Effekte ohne Shader-Zuständigkeit für die Kamera | Zeit und Offset werden auf der CPU aktualisiert; nur die Spielwelt wackelt, UI und Wetter-Overlay bleiben fest |
| 27.11.2026 | Screenshots liegen unter `Assets/screenshots/` ausschließlich für das README | Dokumentationsbilder sollen nicht Teil des Game-Builds sein | README bindet die Bilder ein; Projekt- und Kopier-Wildcards schließen den Ordner aus |
| 27.11.2026 | Der Map-Editor öffnet bestehende `.map`-Dateien direkt aus `Assets/Maps` auch mit älteren Dateinamen; die ASCII-Namensregel gilt nur für neue Karten | Bestehende Karten bleiben bearbeitbar, ohne neue Kartennamen mit problematischen Zeichen zu erzeugen | Die Dateiauswahl beschränkt Öffnen weiterhin auf `.map`-Dateien direkt in `Assets/Maps` |
| 02.12.2026 | Eigenständige, stilisierte 16-Bit-SNES-RPG-Sounds, inspiriert von *Secret of Mana*, ohne Originalsamples | Einheitliche Retro-Klangrichtung mit wiedererkennbaren, aber eigenen Effekten | Angriffssound mit Klangschichten und leichter Tonhöhenvariation; Schritte wechseln zwischen zwei WAV-Varianten |

---

## 15. Offene Fragen
1. Spielperspektive: Top-Down (2D) (festgelegt)
2. Kampfmodell: Echtzeit (festgelegt)
3. Welche Mindest-Hardware soll offiziell unterstützt werden?

---

## 16. Geplante Features
Diese Liste enthält noch nicht implementierte Systeme. Bereits vorhandene Grundlagen wie benannte Spielstände, manuelle Savepoints, NPC-Dialogues und Monologe, grundlegender Nahkampf, Soundeffekte und der Map-Editor gelten nicht als zukünftige Features.

### Gameplay-Features
- [ ] **Erweiterte Gegner-KI und Spieler-Überleben**: Wegfindung, weitere Verhaltensmuster, Tod und Respawn; Patrouille, Verfolgung, aktive Angriffe und Spieler-HP mit Schaden sind bereits vorhanden.
- [ ] **Checkpoint-System**: Automatische Speicher-/Respawn-Punkte und ein festzulegender Fortschrittsverlust bei Niederlage
- [ ] **Crafting-System**: Ressourcen sammeln und Gegenstände oder Ausrüstung herstellen

### UI/UX-Features
- [ ] **Inventar-System**: Gegenstände organisieren, Kategorien und Filter
- [ ] **Quest-Log**: Aktive Quests verfolgen und Belohnungen anzeigen
- [ ] **Skill-Tree und Progression**: Fähigkeiten, Level und Freischaltungen
- [ ] **Tutorial-System**: Interaktive Einleitung für neue Spieler

### Technische Features
- [ ] **Dialogoptionen**: Verzweigte NPC-Gespräche und Auswirkungen auf den Spielverlauf
- [ ] **Hintergrundmusik**: Musik-Wiedergabe und passende Steuerungs-/Einstellungsoptionen
- [ ] **Skript- und Cutscene-System**: Datengetriebene Story-Abläufe und Sequenzen

### Content-Features
- [ ] **Boss-Kämpfe**: Große Gegner mit eigenen Verhaltensmustern und Begegnungen
- [ ] **Nebenquests**: Zusätzliche Missionen und Belohnungen

---

## 17. Änderungsverlauf
| Version | Datum | Änderung | Autor |
|---------|-------|----------|-------|
| v0.1    |       | Initiale Vorlage | |
| v0.2    | 10.11.2026 | Bekannte Projektinfos aus README und DesignDocument vorbefüllt | Ihr Name |
| v0.3    | 10.11.2026 | Prototyp von Win32/GDI auf SFML-Loop, Input und Rendering migriert | Ihr Name |
| v0.4    | 10.11.2026 | Asset-Struktur für Sprites (`Characters`/`Environment`) und 64x64-Standard dokumentiert | Ihr Name |
| v0.5    | 10.11.2026 | Testmap-Dateiformat (`Assets/Maps/0001_TestMap.map`) und Triggerzonen-Ansatz dokumentiert | Ihr Name |
| v0.6    | 10.11.2026 | Neues Environment-Sprite `basic_grass.png` und Map-Kategorie `untergrund` für kollisionslosen Boden ergänzt | Ihr Name |
| v0.7    | 10.11.2026 | Neue große Zusatzkarte `0001_Forest.map` (ca. 40x40 Tiles) plus Forest-Sprite-Familie (`ground/path/tree/bush/rock/stump/flower`) ergänzt | Ihr Name |
| v0.8    | 10.11.2026 | Trigger-gesteuerter Kartenwechsel zwischen `0001_TestMap` und `0001_Forest` mit kurzem Dunkel-Übergang integriert | Ihr Name |
| v0.9    | 11.11.2026 | Spieler-Sprite `main_character.png` als transparentes Pixel-Art im 64x64-Raster überarbeitet | Ihr Name |
| v1.0    | 11.11.2026 | Animiertes Spieler-Spritesheet `jump_man.png` mit 23 Posen eingebunden; Schachbretthintergrund wird beim Laden entfernt | Ihr Name |
| v1.1    | 11.11.2026 | Spieler-Frame-Koordinaten und Framedauer in `Assets/Animations/Characters/player_walk.anim` ausgelagert | Ihr Name |
| v1.2    | 11.11.2026 | Schachbretthintergrund direkt in `jump_man.png` transparent gemacht; Laufzeit-Farbfilter entfernt | Ihr Name |
| v1.3    | 13.11.2026 | HeroFox-Lauf-Spritesheets auf einheitliche 64x64-Frames und Figurengröße angepasst | Ihr Name |

---

## 18. Migrationsnotiz (Win32/GDI -> SFML)
Historisch: Eingabe, Update und Rendering wurden in einen SFML-Hauptloop überführt und die Engine-Daten und -Logik von Win32-Typen entkoppelt. Raster- und Player-Rendering wurden auf SFML portiert.

Nicht-NPC-Kartenobjekte außerhalb des aktiven Ansichtsausschnitts werden vor Texturzugriff und Zeichnen übersprungen; die Reihenfolge sichtbarer Objekte bleibt erhalten. Dies berücksichtigt im Spiel den Kamerazoom und im Editor einschließlich Zielkartenvorschau den gewählten Zoom.

### Möglicher nächster Schritt
Kamera und Viewport als eigenes Modul unter `src/engine` auslagern.
