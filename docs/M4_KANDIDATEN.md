# M4 – Sample-Kandidaten (Stand 2026-12-01)

Für jede Quelle gilt: Lizenz vor dem Einbau in der heruntergeladenen Datei
selbst prüfen (nicht nur auf Webseiten Dritter), Eintrag in
`assets/samples/<quelle>/manifest.json` und `docs/PROVENANCE.md`.
Noch ist nichts heruntergeladen.

## Bewertung

| # | Quelle | Lizenz | Deckt ab | Größe (Download) | Bewertung |
|---|---|---|---|---|---|
| 1 | **MuseScore_General.sf2 v0.2** | MIT (Piano: Public Domain) | alles Priorität A in einem: Grand Piano, Choir Aahs/Oohs, Fretless und Slap Bass, Drums, dazu Strings, Brass, Flute, Pan Flute, Marimba, Kalimba, Glocken | ca. 200 MB SF2 | **Erste Wahl.** Lizenz bereits in Donald D500 geprüft, Extraktor `sf2_extract.py` vorhanden. Qualität GM-typisch, für den M1-Charakter (kurze Loops, 16 bit) gut geeignet. |
| 2 | **Salamander Grand Piano** (Alexander Holm) | CC-BY 3.0 | Konzertflügel, 16 Velocity-Stufen | 394 MB (16 bit / 44,1 kHz), 1,2 GB (24 bit / 48 kHz) | Bestes freies Piano. Zu groß zum Einbetten: als optionaler Download-Pack (eigenes SFZ, User-Slot). Namensnennung nötig. |
| 3 | **VCSL** (Versilian Community Sample Library, Nachfolger von VSCO 2 CE) | CC0 | Upright Pianos, Orchester, Percussion, Keys, ggf. Vokal | je Instrument einzeln, gesamt mehrere GB | Sauberste Lizenz. Zum Auffüllen von Priorität B (Strings, Brass, Mallets) und als zweites Piano. Ob es Chor-Sustains gibt, ist offen. |
| 4 | **Karoryfer** (Big Rusty Drums, Unruly Drums, Swirly Drums …) | CC0 laut SFZ-Instruments-Index; ein älterer Blog nennt CC-BY 3.0 | akustische Drums | je Kit 100–500 MB | Für Drums gut. Lizenzangaben widersprechen sich: nur mit der LICENSE-Datei im Download verwenden. |
| 5 | Univ. of Iowa MIS | nur informell „without restriction“, keine Lizenzdatei | Orchester-Einzeltöne (anechoisch, 16 bit) | groß | **Nicht empfohlen**: keine belastbare Lizenz. |
| 6 | Micah's Choir (Spitfire LABS), Big Cat Choir, Decent Samples Choir | eigene, nicht-freie EULAs | Chor | – | **Nicht verwendbar** für ein freies Projekt mit eingebetteten Samples. |

## Vorschlag

1. **MuseScore_General.sf2** herunterladen (einzige Datei, ca. 200 MB, Quelle
   `ftp.osuosl.org/pub/musescore/soundfont/MuseScore_General/`), mit dem
   Extraktor aus D500 die Multisounds für Piano, Choir, Bass, Drums und Kanon B
   schneiden: kurze Attack-Teile plus Loops, mono, 44,1 kHz. Ziel: unter 40 MB
   im Plugin.
2. Salamander und VCSL als **optionale SFZ-Packs** dokumentieren (der
   User-Slot lädt sie schon heute), nicht einbetten.
3. Organ 2 und Drum-Synthese bleiben eigene Klangerzeugung (erledigt in M3).

## Quellen

- https://sfzinstruments.github.io/pianos/salamander
- https://github.com/sfzinstruments/SalamanderGrandPiano
- https://github.com/sgossner/VCSL
- https://versilian-studios.com/vsco-community/
- https://sfzinstruments.github.io/drums
- https://www.kvraudio.com/developer/karoryfer
- https://theremin.music.uiowa.edu/MIS.html
- https://labs.spitfireaudio.com/micahs-choir
- Donald D500: `THIRD_PARTY.md`, `tools/extract/jobs/musescore_general.json`
