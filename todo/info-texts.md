# Info window: texts that contradict themselves

Status: BUILT (2026-12-30), `v15/planets`: all of A and B after the user's yes ("All of them"). Ice world and star texts were reworded once more, shown to the user. User: "Go through the info text and make sure that there are no
self-defeating illogical text". Checked with about 6,000 bodies in 33,600 snapshots of build b6c10a9. Nothing changed yet.

## A. New wording is enough

| Where | Now | Contradiction | New |
|---|---|---|---|
| Ocean world, composition.cpp:152 | A world covered by one deep sea. | "Water, covers 80%" (rest is ice) | A world of deep water, without any land. |
| Super-Jupiter :167 | A very heavy giant, close to becoming a brown dwarf. | burnt-out brown dwarfs get it too | A giant much heavier than most. |
| planet_words.cpp:234-235 | Interplanetary civilization / Colony, on land | text below: floating towns, clouds, ice | without "on land" |
| Steam world :154 | A world whose seas have boiled into the sky. | "Boiling away", seas left | A world whose seas turn to steam. |
| Ice world :153 | ... to keep its seas open. | "Water, covers 50%" | A world without enough warmth to keep all its seas open. |
| Desert world :149 | A dry world with air, but hardly any water. | "Water, covers 20%" | A world with air, but little water. |
| Brown dwarf, celestial_body.cpp:172 | A failed star, too light for hydrogen fusion, glowing from leftover heat. | has a Fuel row that runs down | A failed star that glows until its little fuel is gone. |
| Red giant :186 | A swollen, cooling star that expands as its core fuel runs low. | gets hotter first | An old star that swells as its fuel runs low. |
| Red supergiant :188 | An enormous dying star destined to explode as a supernova. | 2,300 to 2,867 leave a white dwarf | An enormous old star near its end. |
| Iron world :155, metal asteroid :145 | A dense world ... / A small, heavy lump of metal. | not denser or heavier than others | A world made mostly of metal. / A small lump of metal. |
| Radioactive world :161 | A world warmed by its own radioactive core. | "Made of" names nothing radioactive | A world warmed more by its core than by any star. |

Real-world facts or comparisons in star texts, celestial_body.cpp: 174 red dwarf, 178 yellow dwarf, 180 white star, 184 blue supergiant, 192 pulsar,
198 supermassive black hole. Ticker grammar, space.cpp:719-732: "The Vexmuids unify X", "reach", "fall silent", "collapse".

## B. Needs a change of a word rule or a name (only shown, not simulated)

1. "Red giant" and "Red supergiant" on blue stars (every one above about 1,500): "Giant star" and "Supergiant".
2. Lumpy bodies below 5 called Gas dwarf, Lava, Diamond, Gold or Ruby world.
3. "Life is" beside people is about other life: leave the row out unless natural life is on land.
4. "Solid, glowing" where the rock boils: molten. "Molten" surface with "Solid" core (1,300 K and 2,000 K).
5. "Boiling away" at -56 C without air: "Evaporating". Steam missing in the Air row ("boiled into the sky").
6. "Ice at the poles" up to 90% ice; ocean world with "Solid" above 33 C; ice world without ice (no air, or starless).

After a yes: tests that hold old words are unit_tests.cpp:1069, test_life_forms.py:195, classTextsAreTrue, planet_check_values.json,
test_blue_supergiant_text_fits.
