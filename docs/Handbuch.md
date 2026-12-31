# Veyndir 0.9 für Windows 11 x64

Ein portabler Dateimanager. Die EXE benötigt keine zusätzlich laufende Runtime, keinen Suchdienst und keinen Autostart. Sie ist unsigniert. Das Windows-Standardprogramm für Ordner bleibt unverändert.

## Erster Start und Design

Die Einführung übt Ordnersuche, Vorschau und Ablage mit Beispieldaten. Win+E ist freiwillig und erfordert eine Bestätigung. Unter **… → Einführung** kannst du sie erneut öffnen. **… → Einstellungen → Design** bietet Wie Windows, Hell, Dunkel, Papier, Mitternacht und Tiefschwarz. Unter **Akzentfarbe** stehen feste Farben, der Windows-Akzent und die freie Farbwahl zur Verfügung. Veyndir passt die Helligkeit für die Lesbarkeit an. Die Medienvorschau bleibt dunkel. Windows steuert eigene Dialoge und Kontextmenüs. Design, Sprache und Einführungsstatus stehen unter HKCU\Software\Veyndir.

## Sprache

Unter **… → Einstellungen → Sprache** stehen Deutsch, Englisch, Spanisch, Französisch, Italienisch, Portugiesisch (Brasilien), vereinfachtes Chinesisch und Japanisch zur Wahl. Automatisch richtet sich nach der Windows-Anzeigesprache, bei anderen Sprachen erscheint Englisch. Öffne Veyndir nach der Auswahl erneut. Bereits laufende Fenster und Helfer behalten ihre Sprache bis zum Neustart. Windows-eigene Dialoge folgen weiterhin Windows.

## Windows-Integration

Im Menü **… → Einstellungen** sind die drei neuen Optionen einzeln wählbar. Alle sind beim ersten Start aus. Die Programmeinstellungen für Standardordner und Tabs bleiben davon unabhängig.

- **Win+E für Veyndir** legt das Kürzel bis zum Abschalten auf Veyndir. Nur dafür wird ein Windows-Tastaturhook im Helfer verwendet. Er filtert Win+E ohne Mitschrift oder Speicherung. Andere Tastenkombinationen werden weitergereicht. Fremde Kürzelprogramme, erhöhte Rechte oder der geschützte Desktop können die Umleitung verhindern.
- **Dateidialoghilfe** zeigt neben unterstützten Öffnen-, Speichern- und Ordnerdialogen eine Veyndir-Schaltfläche, sofern Platz ist. Strg+Alt+V funktioniert auch ohne Schaltfläche. Wähle eine Datei, einen Ordner oder ohne Markierung den aktuellen Ordner. In Öffnen-Dialogen mit Mehrfachauswahl sind bis zu acht Dateien und insgesamt 1.024 Zeichen möglich. „Pfad übernehmen“ ersetzt nach Bestätigung das Eingabefeld. Prüfe den Inhalt und bestätige im ursprünglichen Dialog selbst. Dialoge ohne unterstütztes Eingabefeld, individuelle Oberflächen und erhöhte Anwendungen können abweichen.
- **Desktop-Arbeitsfläche** öffnet den persönlichen Desktop-Ordner rahmenlos in der Galerie auf dem Hauptmonitor. Strg+Alt+D holt die Arbeitsfläche nach vorn oder minimiert sie. Alt+F4 schließt sie. Sie enthält Dateien und Verknüpfungen des persönlichen Desktop-Ordners. Virtuelle Symbole und der gemeinsame Desktop aller Benutzer sind nicht enthalten. Die Windows-Shell samt Taskleiste bleibt aktiv.

Bei Win+E oder Dialoghilfe bleibt ein gemeinsamer Helfer mit gelbem Ordnersymbol im Infobereich aktiv, auch wenn alle Dateifenster geschlossen sind. Über das Symbol lassen sich beide einzeln oder zusammen abschalten. Die ausgewählten Funktionen starten bei der nächsten Windows-Anmeldung wieder. Veyndir speichert die Auswahl in der persönlichen Autostartverknüpfung „Veyndir - Windows.lnk“. Bei deaktiviertem Autostart in Windows kann die Wiederherstellung ausbleiben. Alt+F4 schließt die Arbeitsfläche bis zur nächsten Anmeldung. Zum dauerhaften Abschalten den Menüpunkt erneut wählen. Mit der letzten ausgeschalteten Funktion entfällt die Verknüpfung. Vor Verschieben oder Löschen von Veyndir die drei Funktionen abschalten. Die separate Zuordnung für Standardordner bleibt nach Aktivierung dagegen bestehen. Diese Zuordnung vor dem Verschieben oder Löschen von Veyndir wieder ausschalten.

Das gelbe Ordnersymbol mit einem V unten rechts ist in zehn Größen in die EXE eingebettet. Um es erneut zu erzeugen, im Quellordner icon.ps1 mit PowerShell 7 aufrufen. Das normale Build verwendet Veyndir.ico.

## Bedienung im Überblick

Über das Menü mit den drei Punkten erreichst du alle Werkzeuge und Einstellungen.

| Taste | Funktion |
| --- | --- |
| F9 | Zweiten Ordner daneben öffnen oder schließen. Ein markierter Ordner öffnet sich rechts, sonst der aktuelle. Tab wechselt die Seite. |
| Strg+→ oder Strg+← | Die Auswahl aus dem aktiven Bereich auf die andere Seite kopieren. Die rechte Seite hat eine eigene Adresse und eine kompakte Liste. |
| F8 | Ordner rekursiv nach Namen, Typ, Größe und Änderungszeit vergleichen. Ohne zweiten Bereich erscheint ein Ordnerdialog. Gleiche Metadaten garantieren keine identischen Dateiinhalte. Maximal 4.096 Unterschiede. |
| F7 | Die zehn größten Einträge als Flächenkarte. Enter öffnet einen Unterordner, Rücktaste führt nach oben. Logische Größen und Teilsummen aus der vorhandenen Berechnung. |
| Strg+F2 | Auswahl mit Vorschau umbenennen. Beispiel für ein Muster ist „Reise-{n:03}-{name}“. Erweiterungen bleiben erhalten. Namenskonflikte, reiner Wechsel der Großschreibung und Namenstausch sind gesperrt. Strg+Z nimmt die Gruppe zurück. |
| Strg+Alt+F | Dateiinhalte im aktuellen Ordner und Unterordnern durchsuchen. Doppelklick zeigt den Fundort im Explorer. |
| Strg+P | Auch Kürzel wie „rs vid“ für „Reise\\Videos“. Exakte und zusammenhängende Treffer haben Vorrang. Maximal 512 zusätzliche unscharfe Treffer. |

Große Ordner werden in Etappen mit maximal 4.096 Einträgen und einem Zeitbudget von rund sieben Millisekunden pro Leseetappe geladen. Veyndir prüft die Zeit alle 128 Einträge. Die abschließende Sortierung erhält die Auswahl. Strg+A ist nach Abschluss verfügbar. Auf langsamen Netzwerkpfaden können einzelne Windows-Abfragen weiterhin blockieren.

Die Volltextsuche nutzt nur bei Bedarf das mitgelieferte bgrep 0.1.9 in tools. Sie sucht wortwörtlich ohne Beachtung der Großschreibung, auch in versteckten lokalen Dateien bis 64 MiB. Offlineplatzhalter und Verknüpfungen werden ausgelassen. Bis zu 100 Zeilen je Datei und 500 Treffer insgesamt. Kein permanenter Dienst. Lizenzen und Hinweise liegen bei der EXE im Unterordner tools.

Ein Doppelklick auf ZIP, RAR, 7z oder TAR öffnet einen eigenen schreibgeschützten Archivbrowser. Enter öffnet Unterordner, Rücktaste geht hoch, Esc schließt. Die Auswahl oder das ganze Archiv kann in einen neuen Ordner entpackt werden. Dateien werden nicht direkt aus dem Archiv gestartet.

### Weitere optionale Einstellungen

- **Letzte Sitzung wiederherstellen** sichert beim Schließen bis zu 32 Tabs einschließlich aktivem Tab und Ansicht in der lokalen Datei Veyndir-Sitzung.dat. Bei mehreren Fenstern gewinnt das zuletzt geschlossene ohne explizites Ziel. Start mit Ordnerargument umgeht die gespeicherte Sitzung. Abschalten entfernt die Sitzungsdatei.
- **Veyndir als Standard für Ordner** setzt nach Bestätigung nur für das aktuelle Konto die Standardaktion für Dateisystemordner. Das betrifft Programme, die diese Aktion verwenden. Win+E, Laufwerke, der Desktop und Öffnen- und Speichern-Dialoge bleiben unverändert. Vor Verschieben oder Löschen von Veyndir hier wieder abschalten, um die vorherige Einstellung wiederherzustellen.

## Suchen und markieren

| Funktion | So geht es |
| --- | --- |
| Duplikate | Öffne einen lokalen Ordner und wähle **… → Duplikate suchen**. Nur gleich große Kandidaten werden per SHA-256 geprüft und anschließend byteweise verglichen. Ein Doppelklick zeigt den Speicherort. Die Suche löscht nichts. |
| Farbmarkierungen | Wähle Dateien oder Ordner aus und öffne **Rechtsklick → Farbmarkierungen**. Weise eine der sieben Farben zu oder entferne sie. `tag:*` filtert alle Markierungen im aktuellen Ordner, `tag:rot` oder `tag:red` nur rote. |
| Reguläre Ausdrücke | Gib im Filter z. B. `re:^IMG_\d{4}\.(jpg|png)# Veyndir 0.9 für Windows 11 x64

Ein portabler Dateimanager. Die EXE benötigt keine zusätzlich laufende Runtime, keinen Suchdienst und keinen Autostart. Sie ist unsigniert. Das Windows-Standardprogramm für Ordner bleibt unverändert.

## Erster Start und Design

Die Einführung übt Ordnersuche, Vorschau und Ablage mit Beispieldaten. Win+E ist freiwillig und erfordert eine Bestätigung. Unter **… → Einführung** kannst du sie erneut öffnen. **… → Einstellungen → Design** bietet Wie Windows, Hell, Dunkel, Papier, Mitternacht und Tiefschwarz. Unter **Akzentfarbe** stehen feste Farben, der Windows-Akzent und die freie Farbwahl zur Verfügung. Veyndir passt die Helligkeit für die Lesbarkeit an. Die Medienvorschau bleibt dunkel. Windows steuert eigene Dialoge und Kontextmenüs. Design, Sprache und Einführungsstatus stehen unter HKCU\Software\Veyndir.

## Sprache

Unter **… → Einstellungen → Sprache** stehen Deutsch, Englisch, Spanisch, Französisch, Italienisch, Portugiesisch (Brasilien), vereinfachtes Chinesisch und Japanisch zur Wahl. Automatisch richtet sich nach der Windows-Anzeigesprache, bei anderen Sprachen erscheint Englisch. Öffne Veyndir nach der Auswahl erneut. Bereits laufende Fenster und Helfer behalten ihre Sprache bis zum Neustart. Windows-eigene Dialoge folgen weiterhin Windows.

## Windows-Integration

Im Menü **… → Einstellungen** sind die drei neuen Optionen einzeln wählbar. Alle sind beim ersten Start aus. Die Programmeinstellungen für Standardordner und Tabs bleiben davon unabhängig.

- **Win+E für Veyndir** legt das Kürzel bis zum Abschalten auf Veyndir. Nur dafür wird ein Windows-Tastaturhook im Helfer verwendet. Er filtert Win+E ohne Mitschrift oder Speicherung. Andere Tastenkombinationen werden weitergereicht. Fremde Kürzelprogramme, erhöhte Rechte oder der geschützte Desktop können die Umleitung verhindern.
- **Dateidialoghilfe** zeigt neben unterstützten Öffnen-, Speichern- und Ordnerdialogen eine Veyndir-Schaltfläche, sofern Platz ist. Strg+Alt+V funktioniert auch ohne Schaltfläche. Wähle eine Datei, einen Ordner oder ohne Markierung den aktuellen Ordner. In Öffnen-Dialogen mit Mehrfachauswahl sind bis zu acht Dateien und insgesamt 1.024 Zeichen möglich. „Pfad übernehmen“ ersetzt nach Bestätigung das Eingabefeld. Prüfe den Inhalt und bestätige im ursprünglichen Dialog selbst. Dialoge ohne unterstütztes Eingabefeld, individuelle Oberflächen und erhöhte Anwendungen können abweichen.
- **Desktop-Arbeitsfläche** öffnet den persönlichen Desktop-Ordner rahmenlos in der Galerie auf dem Hauptmonitor. Strg+Alt+D holt die Arbeitsfläche nach vorn oder minimiert sie. Alt+F4 schließt sie. Sie enthält Dateien und Verknüpfungen des persönlichen Desktop-Ordners. Virtuelle Symbole und der gemeinsame Desktop aller Benutzer sind nicht enthalten. Die Windows-Shell samt Taskleiste bleibt aktiv.

Bei Win+E oder Dialoghilfe bleibt ein gemeinsamer Helfer mit gelbem Ordnersymbol im Infobereich aktiv, auch wenn alle Dateifenster geschlossen sind. Über das Symbol lassen sich beide einzeln oder zusammen abschalten. Die ausgewählten Funktionen starten bei der nächsten Windows-Anmeldung wieder. Veyndir speichert die Auswahl in der persönlichen Autostartverknüpfung „Veyndir - Windows.lnk“. Bei deaktiviertem Autostart in Windows kann die Wiederherstellung ausbleiben. Alt+F4 schließt die Arbeitsfläche bis zur nächsten Anmeldung. Zum dauerhaften Abschalten den Menüpunkt erneut wählen. Mit der letzten ausgeschalteten Funktion entfällt die Verknüpfung. Vor Verschieben oder Löschen von Veyndir die drei Funktionen abschalten. Die separate Zuordnung für Standardordner bleibt nach Aktivierung dagegen bestehen. Diese Zuordnung vor dem Verschieben oder Löschen von Veyndir wieder ausschalten.

Das gelbe Ordnersymbol mit einem V unten rechts ist in zehn Größen in die EXE eingebettet. Um es erneut zu erzeugen, im Quellordner icon.ps1 mit PowerShell 7 aufrufen. Das normale Build verwendet Veyndir.ico.

## Bedienung im Überblick

Über das Menü mit den drei Punkten erreichst du alle Werkzeuge und Einstellungen.

| Taste | Funktion |
| --- | --- |
| F9 | Zweiten Ordner daneben öffnen oder schließen. Ein markierter Ordner öffnet sich rechts, sonst der aktuelle. Tab wechselt die Seite. |
| Strg+→ oder Strg+← | Die Auswahl aus dem aktiven Bereich auf die andere Seite kopieren. Die rechte Seite hat eine eigene Adresse und eine kompakte Liste. |
| F8 | Ordner rekursiv nach Namen, Typ, Größe und Änderungszeit vergleichen. Ohne zweiten Bereich erscheint ein Ordnerdialog. Gleiche Metadaten garantieren keine identischen Dateiinhalte. Maximal 4.096 Unterschiede. |
| F7 | Die zehn größten Einträge als Flächenkarte. Enter öffnet einen Unterordner, Rücktaste führt nach oben. Logische Größen und Teilsummen aus der vorhandenen Berechnung. |
| Strg+F2 | Auswahl mit Vorschau umbenennen. Beispiel für ein Muster ist „Reise-{n:03}-{name}“. Erweiterungen bleiben erhalten. Namenskonflikte, reiner Wechsel der Großschreibung und Namenstausch sind gesperrt. Strg+Z nimmt die Gruppe zurück. |
| Strg+Alt+F | Dateiinhalte im aktuellen Ordner und Unterordnern durchsuchen. Doppelklick zeigt den Fundort im Explorer. |
| Strg+P | Auch Kürzel wie „rs vid“ für „Reise\\Videos“. Exakte und zusammenhängende Treffer haben Vorrang. Maximal 512 zusätzliche unscharfe Treffer. |

Große Ordner werden in Etappen mit maximal 4.096 Einträgen und einem Zeitbudget von rund sieben Millisekunden pro Leseetappe geladen. Veyndir prüft die Zeit alle 128 Einträge. Die abschließende Sortierung erhält die Auswahl. Strg+A ist nach Abschluss verfügbar. Auf langsamen Netzwerkpfaden können einzelne Windows-Abfragen weiterhin blockieren.

Die Volltextsuche nutzt nur bei Bedarf das mitgelieferte bgrep 0.1.9 in tools. Sie sucht wortwörtlich ohne Beachtung der Großschreibung, auch in versteckten lokalen Dateien bis 64 MiB. Offlineplatzhalter und Verknüpfungen werden ausgelassen. Bis zu 100 Zeilen je Datei und 500 Treffer insgesamt. Kein permanenter Dienst. Lizenzen und Hinweise liegen bei der EXE im Unterordner tools.

Ein Doppelklick auf ZIP, RAR, 7z oder TAR öffnet einen eigenen schreibgeschützten Archivbrowser. Enter öffnet Unterordner, Rücktaste geht hoch, Esc schließt. Die Auswahl oder das ganze Archiv kann in einen neuen Ordner entpackt werden. Dateien werden nicht direkt aus dem Archiv gestartet.

### Weitere optionale Einstellungen

- **Letzte Sitzung wiederherstellen** sichert beim Schließen bis zu 32 Tabs einschließlich aktivem Tab und Ansicht in der lokalen Datei Veyndir-Sitzung.dat. Bei mehreren Fenstern gewinnt das zuletzt geschlossene ohne explizites Ziel. Start mit Ordnerargument umgeht die gespeicherte Sitzung. Abschalten entfernt die Sitzungsdatei.
- **Veyndir als Standard für Ordner** setzt nach Bestätigung nur für das aktuelle Konto die Standardaktion für Dateisystemordner. Das betrifft Programme, die diese Aktion verwenden. Win+E, Laufwerke, der Desktop und Öffnen- und Speichern-Dialoge bleiben unverändert. Vor Verschieben oder Löschen von Veyndir hier wieder abschalten, um die vorherige Einstellung wiederherzustellen.

 ein. Mit **Strg+Umschalt+F** suchst du auch in Unterordnern. Die Suche ignoriert Großschreibung. Sie unterstützt Gruppen, Alternativen, Zeichenklassen und Wiederholungen. Rückverweise und Lookaround sind ausgeschlossen. |

Die Duplikatsuche überspringt leere Dateien, Verknüpfungen, reine Online-Inhalte und mehrfach vorkommende Hardlinks. Sie erfasst höchstens 65.536 Dateien, 8 MiB für Pfade, 128 Verzeichnisebenen und 4.096 Ergebniszeilen. Beachte die Zahl der übersprungenen Einträge.

Farben gehören zum Pfad. Beim Umbenennen oder Verschieben wechseln sie nicht mit. Eine spätere Datei unter demselben Pfad kann die alte Farbe erhalten. Die Angaben liegen unter `HKCU\Software\Veyndir\Tags`, begrenzt auf 4.096 Markierungen und 1 MiB pro Ordner. Die Dateien selbst bleiben unverändert.

## Schnellpfad und Vorschau

Strg+P oder die Schaltfläche links oben öffnet den Schnellpfad. Ohne Eingabe siehst du die zuletzt besuchten und angehefteten Orte. Mit einem Suchwort wie „Reise“ erscheinen ausschließlich Ordner, deren vollständiger Pfad den Text enthält. Exakter Ordnername, Namensanfang und sonstige Namensbestandteile kommen vor Treffern in übergeordneten Pfaden. Die Reihenfolge bleibt ab dem ersten manuellen Auswählen stabil. Spätere Treffer werden unten ergänzt.

- Mit ↑ und ↓ blättern. Rechts siehst du bis zu zehn Einträge als Vorschau. Die Zählung stoppt nach 512 Einträgen. Der aktuelle Tab bleibt unverändert.
- Enter öffnet das Ziel, Strg+Enter öffnet es im neuen Tab, Esc schließt die Ansicht.
- Die Suche greift zuerst auf die aktuelle Liste und besuchte Orte zurück, dann auf den Windows-Index. Nach kurzer Tipp-Pause durchsucht sie zusätzlich lokale Festplatten im Hintergrund. Mit dem Schließen oder Ändern der Eingabe bricht der alte Suchlauf ab. Es gibt keinen permanenten Veyndir-Index.
- Bei breiten Suchbegriffen, langsamen Laufwerken oder fehlender Indizierung kann das Vervollständigen der Liste dauern. Ohne Berechtigung, in nicht indizierten Cloud-Platzhaltern, Netzwerkpfaden und hinter Verzeichnisverknüpfungen ist Vollständigkeit nicht garantiert. Die Vorschau liest Namen, keine Dateiinhalte.

## Seitenleiste und Ablage

Ziehe einen oder mehrere Ordner auf die Ortsliste zum Anheften. Dateien und doppelte Einträge werden ausgelassen. Ordner bleiben am bisherigen Ort. Die zehn zusätzlichen Plätze werden über die Sitzungen hinweg gespeichert. Öffne einen Favoriten und drücke Strg+D zum Lösen.

Die Ablage ist pro Fenster temporär. Mit Strg+Leertaste oder dem Kontextmenü sammelst du Dateien und Ordner aus verschiedenen Verzeichnissen. Öffne das Ziel und klicke links unten auf „Ablage“ oder drücke Strg+Umschalt+Leertaste. Die Optionen „Hierher kopieren“ und „Hierher verschieben“ betreffen jeweils die gesamte Ablage. Das Verschieben erfordert eine Bestätigung. Entfernen und Leeren betreffen nur die Verweise und ändern keine Originale. Die Windows-Zwischenablage bleibt unverändert. Nur erfolgreich übertragene Einträge verschwinden. Vor dem Einfügen oder Übertragen aus der Ablage zeigt Veyndir Namenskonflikte im Ziel und innerhalb der Auswahl an. Du kannst beide behalten, Konflikte überspringen oder abbrechen. Die Entscheidung gilt für die ganze Auswahl.

## Bedienung

Beim Start öffnet Veyndir das Benutzerprofil. Alternativ einen Ordner als erstes Argument übergeben. Die linke Leiste enthält Windows-Ordner, Laufwerke und angeheftete Orte. Doppelklick öffnet ZIP-, RAR-, 7z- und TAR-Archive im Archivbrowser. Andere Dateien öffnet Windows mit der zugeordneten Anwendung. Die Adressleiste zeigt die letzten Pfadsegmente. Ein Klick auf einen übergeordneten Ordner navigiert direkt dorthin. Ein Klick auf den letzten Abschnitt oder Strg+L öffnet die vollständige Adresse zur Eingabe.

| Tasten | Funktion |
| --- | --- |
| Leertaste, ← / →, Esc | Vorschau öffnen, blättern und schließen |
| Strg+G | Galerie oder Details für den aktiven Tab |
| Strg+Z | Letzten unterstützten Vorgang nach Bestätigung zurücknehmen |
| Strg+Alt+T | Terminal im aktuellen Ordner öffnen |
| Strg+Umschalt+T | Zuletzt geschlossenen Ordner als Tab öffnen |
| Strg+Umschalt+Tab, Strg+1 bis 9 | Vorheriger oder nummerierter Tab |
| Mittelklick | Ordner in neuem Tab öffnen oder Tab schließen |
| F1 | Kurzhilfe |
| Strg+L, F6 | Adresse bearbeiten, zwischen Adresszeile, Filter und Liste wechseln |
| Alt+Links / Rechts / Hoch | Zurück, vorwärts, eine Ebene höher |
| Strg+N, Strg+T, Strg+W, Strg+Tab | Neues Fenster, Tab öffnen, schließen, wechseln |
| Strg+Enter | Gewählten Ordner im neuen Tab öffnen |
| Strg+D oder Stern | Aktuellen Ordner anheften oder lösen, bis zu zehn |
| Strg+F, F3 | Im aktuellen Ordner nach Namensbestandteil filtern |
| Strg+Umschalt+F | Den eingegebenen Begriff auch in Unterordnern suchen |
| Esc | Filter löschen oder Suche beenden |
| F5, Strg+H | Neu einlesen, verborgene und Systemdateien einblenden |
| F2, Strg+Umschalt+N | Umbenennen, Ordner erstellen |
| Strg+A / C / X / V | Alle auswählen, kopieren, ausschneiden, einfügen |
| Strg+Umschalt+C | Pfade kopieren |
| Alt+Enter, Entf | Eigenschaften, Windows-Löschbefehl nach Rückfrage |

Der lokale Filter versteht auch `ext:pdf`, `:ordner`, `:dateien`, `>100MB` oder `<1GiB`. Größenfilter rechnen mit 1024er-Schritten. Die Tiefensuche unterstützt Namen, Endungen und Dateigrößen. Sie zeigt bis zu 4.096 Treffer nach Abschluss. Im Suchmodus öffnet Rechtsklick den Speicherort in Windows. Zum Bearbeiten den Suchmodus verlassen. Über das Menü mit den drei Punkten öffnest du den Windows-Explorer. Versteckte Dateien, Ordner und Systemeinträge sind standardmäßig sichtbar und in der Liste gedämpft dargestellt. Rechtsklick auf eine freie Stelle öffnet das Ordnermenü mit Terminal, Ansichten und Schaltern. Per Rechtsklick auf einen Ordner startet das Terminal in diesem Unterordner. Als Ersatz für Windows Terminal dient Windows PowerShell ohne Profil.

## Größen und Datenschutz

Bis zu zwei Hintergrundthreads starten bei Bedarf und beenden sich nach fünf Sekunden Leerlauf. Sichtbare Ordner werden bevorzugt. Veyndir summiert logische Dateigrößen auf lokalen Festplatten und SSDs. Das kann bei großen Verzeichnissen viel Lesearbeit für Metadaten verursachen. Die Schaltfläche Ordnergrößen stoppt den Scan. Versteckte Inhalte werden bei der Summierung berücksichtigt. Lokal verfügbare OneDrive-Einträge zählen mit. Onlineplatzhalter, Verzeichnisverknüpfungen, unzugängliche Pfade und sehr tiefe Teilbäume werden übersprungen. Eine Teilsumme trägt ≥, ausstehende Berechnungen … und nicht berechnete Ordner —. Vollständige Summen bleiben pro Fenster für bis zu zwei Minuten in einem begrenzten Cache mit sechs Verzeichnissen und je 128 Plätzen. Bei gemeldeten Änderungen im Unterbaum und beim Aktualisieren mit F5 wird neu gerechnet. **≈** kennzeichnet den letzten vollständigen Wert (höchstens zehn Minuten alt) während der Aktualisierung. Filter, Summen, Sortierung und Speicheranalyse verwenden diese Näherung nicht. Bei einer Serie von Änderungen wartet der Hintergrundscan eine kurze Ruhephase ab. Hardlinks werden pro Verzeichniseintrag gezählt. F5 aktualisiert auch Größen bei Änderungen innerhalb tieferer Unterordner.

Kein persistenter Dateikatalog. Angeheftete Orte stehen in %LOCALAPPDATA%\Veyndir-Orte.ini. Vor dem Entfernen alle Windows-Integrationen sowie die Sitzungswiederherstellung abschalten. Dann alle Fenster schließen und den entpackten Ordner und eigene Verknüpfungen entfernen.

## Galerie, Vorschau und Cloud

Die Galerie nutzt die Windows-Bildcodecs und lädt Vorschaubilder im Hintergrund in einen begrenzten Zwischenspeicher mit bis zu 144 Kacheln. Bei sehr großen Bildern, fehlenden Codecs oder Onlineplatzhaltern erscheinen Ersatzsymbole. Die Leertaste zeigt Bilder, Text und Quellcode bis 128 KiB sowie Archivlisten. PDFs lassen sich mit Bild ↑ und Bild ↓ durchblättern. Bei modernen Word-, Excel- und PowerPoint-Dateien zeigt Veyndir einen begrenzten Textauszug ohne Layout und ohne Makroausführung. Bei älteren Formaten sind allenfalls Dokumenteigenschaften verfügbar. Die stumme Videovorschau startet pausiert. K oder Klick startet oder pausiert, J und L springen fünf Sekunden. Verfügbare Videoformate hängen von Windows und installierten Codecs ab.

Die Cloud-Spalte verwendet Windows-Dateiattribute und die Cloud-Files-Schnittstelle. Je nach Anbieter erscheinen beispielsweise „Nur online“, „Teilweise lokal“, „Angeheftet“ oder „Synchronisiert“. Ohne solche Metadaten bleibt die Spalte leer. F5 liest den Status erneut ein. Die Anzeige ist kein Fortschrittsmonitor für Uploads. Die Balken unter den Ordnergrößen beziehen sich auf den größten sichtbaren Ordner.

## Archive und Rückgängig

Die Schaltfläche ZIP erstellt aus der Auswahl ein neues ZIP im aktuellen Ordner. Rechtsklick auf ZIP, RAR, 7z oder TAR bietet Entpacken in einen neuen Nachbarordner. Die Vorschau zeigt bis zu 1.000 Einträge. Das Entpacken ist auf 100.000 Einträge und 64 GiB begrenzt. Bei einem Abbruch können unvollständige Ergebnisse bleiben. Die Funktionen setzen die auf diesem Windows-11-Rechner verfügbare Systembibliothek archiveint.dll voraus. Auch komprimierte TAR-Archive wie .tar.gz, .tar.bz2, .tar.xz und .tar.zst lassen sich je nach Windows-Codec lesen. Für verschlüsselte ZIP-Dateien erscheint beim Entpacken eine maskierte Passworteingabe. Das Passwort wird nicht gespeichert. Bei verschlüsselten 7z- und RAR-Dateien kann Veyndir nach Rückfrage den separat installierten 7-Zip-Dateimanager öffnen. Dort gelten dessen Einstellungen und Grenzen. Erstellen kannst du in Veyndir nur ZIP. Eine direkte Bearbeitung im Archiv ist nicht vorgesehen.

Strg+Z verwendet einen Verlauf von bis zu 32 Aktionen pro Sitzung. Unterstützt sind Umbenennen mit F2, Anlegen leerer Ordner, reguläres Kopieren und Verschieben per Einfügen sowie Papierkorb-Vorgänge mit von Windows gelieferter Wiederherstellungsreferenz. Bei Konflikten kann Veyndir die Rücknahme ablehnen. Beim Rückgängigmachen von Ordnerkopien können auch inzwischen hinzugefügte Inhalte mit der Kopie in den Papierkorb gelangen. Den Bestätigungsdialog beachten. Drag-and-drop, Archivaktionen, externe Shell-Erweiterungen und Änderungen anderer Anwendungen werden nicht protokolliert. Der Verlauf endet beim Schließen der App.

## Tests und Grenzen

Die Erprobung verwendete lokale Beispieldaten. Geprüft wurden Tabs mit Ansichtswechsel und Wiederöffnen, Galerie, Vorschau, Größen, ZIP-Erstellung, ZIP-/RAR-/RAR5-Entpacken sowie das Zurücknehmen von Umbenennungen und Verschiebungen und Schutzprüfungen für geänderte Ziele. Netzwerkpfade, sehr lange Pfade und Shell-Erweiterungen können sich anders verhalten als im Explorer.
