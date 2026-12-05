# M4 – Sample candidates (as of 2026-12-01)

For every source: check the licence in the downloaded file itself before
using it (not only on third-party web pages), and add an entry to
`assets/samples/<source>/manifest.json` and `docs/PROVENANCE.md`.
Nothing has been downloaded yet.

## Rating

| # | Source | Licence | Covers | Size (download) | Rating |
|---|---|---|---|---|---|
| 1 | **MuseScore_General.sf2 v0.2** | MIT (piano: public domain) | All of priority A in one: grand piano, choir aahs/oohs, fretless and slap bass, drums, plus strings, brass, flute, pan flute, marimba, kalimba, bells | approx. 200 MB SF2 | **First choice.** Licence already checked in Donald D500, extractor `sf2_extract.py` exists. Quality typical of GM, well suited to the M1 character (short loops, 16 bit). |
| 2 | **Salamander Grand Piano** (Alexander Holm) | CC-BY 3.0 | Concert grand, 16 velocity layers | 394 MB (16 bit / 44.1 kHz), 1.2 GB (24 bit / 48 kHz) | Best free piano. Too large to embed: as an optional download pack (its own SFZ, user slot). Attribution required. |
| 3 | **VCSL** (Versilian Community Sample Library, successor of VSCO 2 CE) | CC0 | Upright pianos, orchestra, percussion, keys, possibly vocals | per instrument, several GB in total | Cleanest licence. To fill up priority B (strings, brass, mallets) and as a second piano. Whether it has choir sustains is open. |
| 4 | **Karoryfer** (Big Rusty Drums, Unruly Drums, Swirly Drums …) | CC0 according to the SFZ Instruments index; an older blog says CC-BY 3.0 | Acoustic drums | 100–500 MB per kit | Good for drums. The licence statements contradict each other: use only with the LICENSE file in the download. |
| 5 | Univ. of Iowa MIS | only informally "without restriction", no licence file | Single orchestral notes (anechoic, 16 bit) | large | **Not recommended**: no reliable licence. |
| 6 | Micah's Choir (Spitfire LABS), Big Cat Choir, Decent Samples Choir | their own, non-free EULAs | Choir | – | **Not usable** for a free project with embedded samples. |

## Proposal

1. Download **MuseScore_General.sf2** (a single file, approx. 200 MB, source
   `ftp.osuosl.org/pub/musescore/soundfont/MuseScore_General/`) and cut the
   multisounds for piano, choir, bass, drums and canon B with the extractor
   from D500: short attack parts plus loops, mono, 44.1 kHz. Target: under
   40 MB in the plugin.
2. Document Salamander and VCSL as **optional SFZ packs** (the user slot
   already loads them today), do not embed them.
3. Organ 2 and the drum synthesis stay sound generation of our own (done in
   M3).

## Sources

- https://sfzinstruments.github.io/pianos/salamander
- https://github.com/sfzinstruments/SalamanderGrandPiano
- https://github.com/sgossner/VCSL
- https://versilian-studios.com/vsco-community/
- https://sfzinstruments.github.io/drums
- https://www.kvraudio.com/developer/karoryfer
- https://theremin.music.uiowa.edu/MIS.html
- https://labs.spitfireaudio.com/micahs-choir
- Donald D500: `THIRD_PARTY.md`, `tools/extract/jobs/musescore_general.json`
