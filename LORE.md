# VOIDHAUL v2: "The Spires" lore bible

This replaces the v1 "Shattered Reach" setting (v1 is preserved at git tag `v1-shattered-reach`).
Every name, description, dialogue line and visual in the game must follow this document.
Mechanics stay the same except where marked **MECHANIC**.

## Tone
A light post-apocalypse. Humanity lost a war against the Space Elves and lives on as a ruled people.
It is grim, but people still crack jokes, haggle and survive. The style mixes Roman-imperial ruins,
Asian-infused cyberpunk slums, magic-irradiated wasteland, and surreal metaphysical jungle.
Most magic is mundane ("magical bookkeeping": ledgers, permits, sealed contracts); the military uses are the scary ones.

## History
- The system was once the **Aurelian Imperium**, a human empire built like Rome: senates, legions, roads, marble.
- The **Space Elves** first came to humans as bodiless beings of pure magic. They taught humans to tame magic.
- Humans helped the Elves **take bodies**: they built them flesh. Once incarnated, the Elves made war.
- The war was **the Unmaking**, and the Imperium lost it. That was ~60 years before the game.

## Magic: the Five Elements
- Magic is built on five elements: **Fire, Water, Metal, Wood, Earth**.
- Elves control magic intuitively, as a whole. Humans can cast too, but only by **splitting magic into the base elements and recombining them**. This human technique is **alchemy**.
- **MECHANIC: magic acts like radiation.** Exposure builds up as **Bloom**. The more magic around you, the more you mutate, sicken and "bloom".
- Damage type `DT_PSI` is renamed **Essence** (raw magic). Stat `ST_PSI` is renamed **Essence** (your magic power).
- The other damage types stay: Kinetic, Fire, Shock, Toxin, Blast.

## Places (the system)
| Place | What it is | Game use |
|---|---|---|
| **Capitolis** | The central world where most humans live. | Sector 1 |
| **The Spires** | Giant fenced arcology towers that serve as reservations. Your tier depends on how useful you are to the Elf government: the more useful, the higher you live. The bottom tiers are the **Undertiers** (Asian-infused cyberpunk: neon, lanterns, rain, noodle stalls, poverty). The Elves live at the very top, in the **Crown**. | Missions in Undertier and Spire Tier environments |
| **The Pale** | Desolate magic-irradiated wasteland outside the Spires. The Elves run **experiment sites** out there. | Bloom Lab missions, The Pale environment |
| **Lucina** | Capitolis's moon, once the Imperium's great military base, **Castra Lucina**. The Elves dropped a **magic nuke** on it. It is now the **Overgrowth**: impenetrable, metaphysical, ever-shifting magic jungle. The descendants of the cut-off garrison still live there, several generations on, losing technology and knowledge. It is surreal, and in places **time flows wrong**. | Sector 2, Overgrowth environment |
| **Cinder** | The inner planet, with an irradiated surface. Above it orbits **the Ark Aquila**, a huge shuttle that holds the **Senate-in-Exile**: the last Imperial government and legions. Mad-Max politics among cliques: the **Doves** (negotiate with the Elves), the **Talons** (fight on) and the **Scrappers** (loot Cinder and the Ark itself). | Exile Ark environment, outposts and quest givers |
| **Hadal** | The farthest, coldest planet, where magic works least. Home of the **Gwantso** (squid-dwarves). Untouched by the war, they keep an uncomfortable peace with the Elves. | Traders, anti-magic gear |

The player's ship, **the Grey Mare**, is an unregistered cutter running jobs between all of these places.
The player works mostly for the Talons of the Senate-in-Exile, but takes anyone's coin.

Campaign (3 sectors):
1. **Capitolis Undertiers and the Pale.** Boss gate: a Triad Dragonhead or an Akma war-leader.
2. **Lucina, the Overgrowth.** Boss: the Mother of Thorns.
3. **The Crown of Spire One.** Final boss: a **Keonagma**, a true Elf.

Victory text: you killed something that was not supposed to be killable, and every Spire saw it.

## Peoples
- **Keonagma**: the full-blood Space Elves (from Korean, roughly "holy/divine ones").
  - There are very few of them. They are long-lived and rule through a **gerontocratic court**, **the Thousand-Year Court**.
  - They use an intricate script (the **Ninefold Script**) and enforce strict castes.
  - You almost never meet one. If you do, you are probably dead: they **bend and warp reality** around them.
  - Not playable. Final boss only.
- **Akma** (in full **Banyola Akma**): human/Elf hybrids that the Elves bred as their army and administrators.
  - Eldar-like: graceful, with some real magic control, but physically killable.
  - A few defect.
- **Gwantso**: the space-dwarves of Hadal, **evolved from squids**. They have **tentacles instead of beards** and ink-dark eyes.
  - Classic space-dwarves: stubborn, industrial, clan-proud.
  - Masters of **anti-magic and anti-radiation** tech.
- **Humans**: the losers of the war. Most live in the Spires.

### Playable races (replacing the v1 races; keep each race's array index and look slot)
| idx | v1 | v2 race | tag | look slot / visual |
|---|---|---|---|---|
| 0 | Driftborn | **Spireborn** (human) | "Human, raised in the Undertiers" | LK_DRIFT: human |
| 1 | Kharn | **Gwantso** | "Squid-dwarf of Hadal" | LK_KHARN: stout dwarf with **tentacle beard**, darker blue-grey or teal skin, ink-black eyes |
| 2 | Skrit | **Paleborn** | "Escaped experiment from the Pale pens" | LK_SKRIT: rat-like beast-human the Elves bred in the Pale labs; add crystal Bloom growths |
| 3 | Vel'Sari | **Akma** | "Half-Elf defector" | LK_VEL: tall, pale, luminous eyes, **long pointed ears**, elegant |
| 4 | Chassis | **Castrani** | "Moonborn of the lost Lucina garrison" | LK_CHASSIS: human sealed in ancestral Imperial armor that nobody can repair any more; vines and moss on it |
| 5 | Gorvak | **Legionary** | "Soldier of the Senate-in-Exile" | LK_GORVAK: big human in Roman-style legion kit, **crested helmet instead of horns** |

The racial mechanics and traits stay. Rename the flavour so it fits, e.g.:
- Gwantso keep the high-HP/armor/tox-resist profile and gain **Bloom resistance** (see Mechanics).
- Akma get the Essence bonus.
- Paleborn keep vent crawling.
- Castrani keep the robot-like toughness.
- Legionaries keep knockback.

## Classes (keep the mechanics, rename the flavour)
| v1 | v2 | sub 0 | sub 1 |
|---|---|---|---|
| Breacher | **Breacher** (Talon shock trooper) | Juggernaut | Wrecker |
| Deadeye | **Deadeye** | Sniper | Pistolero |
| Technician | **Wardbreaker** (cracks Elf wards and constructs) | **Rigger** (was Engineer) | Saboteur |
| Corpsman | **Apothecary** (alchemical field medic) | Surgeon | Chemist |
| Void-Touched | **Alchemist** (splits and recombines the five elements) | **Flowwalker** (was Riftwalker; Water and Wood: teleport is "Flowstep") | **Sealbinder** (was Mindbreaker; Metal and Earth seals bind minds: Dominate becomes "Binding Seal") |

Rename skills only where the lore needs it:
- Mind Spike → **Elemental Lance**
- Riftstep → **Flowstep**
- Dominate → **Binding Seal**
- Psychic Scream → **Five-Fold Burst**
- Rift Swap → **Tide Swap**
- Mass Hysteria → **Seal of Dread**
- Remote Hack → **Ward Crack**
- Deploy Turret → keep
- Gravity Well → **Earthpull**

## Enemy factions (keep enum order and stats unless noted)
| enum | v1 | v2 faction | notes |
|---|---|---|---|
| F_MURMUR | The Murmur | **The Bloomed** | Magic-mutated experiments and Overgrowth aberrations |
| F_REAVER | Reaver Clans | **Lantern Triads** | Undertier gangs; also the exile Scrapper cliques |
| F_MACHINE | Concord Machines | **The Thousand-Year Court** | Elf constructs plus Akma soldiers |

| v1 enemy | v2 enemy | flavour |
|---|---|---|
| Husk | **Bloomed** | A human who soaked up too much magic; crystal growths |
| Spitter | **Sapspitter** | Wood-bloom; spits toxic sap |
| Bloater | **Gasbloom** | Swollen spore-sac; bursts |
| Stalker | **Glasshound** | Elf-bred hunting beast; fast, eyeless |
| Choir Wretch | **Unmade Adept** | Alchemist consumed by Bloom; casts Essence bolts |
| The Brood Mother (boss) | **Mother of Thorns** | Overgrowth heart-tree beast; spawns Bloomed |
| Reaver Thug | **Triad Enforcer** | |
| Reaver Gunner | **Triad Gunner** | |
| Reaver Scatter | **Triad Shotgunner** | |
| Reaver Pyro | **Lantern Burner** | Burns things with lantern oil |
| Reaver Warlord (boss) | **Triad Dragonhead** | In stolen Akma armor |
| Sentry Drone | **Ward Wisp** | Floating Elf-script construct; hackable (ward-crackable) |
| Security Turret | **Sentinel Totem** | Jade pillar that fires bolts |
| Warden Mech | **Jade Golem** | Riot construct |
| Hunter-Killer | **Akma Blade** | Half-Elf duelist. Living, so **no EF_MACHINE**; mutual Essence |
| Warden Prime (boss) | **Keonagma** | True Elf. **MECHANIC: Reality Warp.** Not a machine. |
| Decoy Beacon | **Decoy Lantern** | |
| Auto-Turret | **Auto-Turret** | |
| Survivor | **Survivor** | Someone hiding from whatever came through |

## Environments (keep enum order)
| enum | v2 name | look |
|---|---|---|
| ENV_HULL | **Undertier** | Cramped Asian cyberpunk slum tier. Wet dark floors; **neon pink and cyan signs**; red paper lanterns; hanging cables; noodle-stall clutter; Ninefold-script posters |
| ENV_CRYO | **Spire Tier** | Elf-administered upper tiers. **White marble and jade**, thin gold trim, cold clean light, ritual calligraphy panels |
| ENV_BIO | **Overgrowth** | Lucina magic jungle. Roots through ruined Imperial concrete; bioluminescent violet-green; floating motes. **MECHANIC: time pockets** |
| ENV_FOUNDRY | **Exile Ark** | Decks of the Ark Aquila. Rust, patched plating, Senate banners (purple/gold eagle), barrel fires: Mad Max in orbit |
| ENV_SCRAP | **The Pale** | Elf experiment site in the wasteland. Ash-white dust, sickly yellow light, specimen pens, warning wards |
| ENV_REACTOR | **Essence Well** | Elf ritual reactor core. Violet and blue glowing well, floating script-rings, high Bloom |

Node types:
| v1 | v2 |
|---|---|
| Home Drift | **Grey Mare** |
| Derelict | **Ruin** |
| Station | **Spire Block** |
| Outpost | **Talon Outpost** |
| Murmur Hive | **Bloom Lab** |
| Trader | **Gwantso Trader** |
| Distress Beacon | **Distress Call** |
| Lattice Gate | **Ward Gate** |

## Items
Manufacturers and prefixes:
| v1 | v2 | note |
|---|---|---|
| Reaver | **Triad** | |
| Concord-issue | **Legion-issue** | Old Imperial military stock |
| Kharn-forged | **Gwantso-forged** | |
| Murmur-touched / Murmur-grown | **Bloom-touched / Bloom-grown** | |
| Relic | **Imperial Relic** | Masterwork from the Imperium's golden age |
| Halvard, Overclocked, Prototype, Scrap, Rusted, Patched, Insulated, Sealed | keep | |

- Psi weapons ("Psi Focus" and similar) become **alchemical foci**: "Alchemic Focus", "Element Censer".
- Psi-Salt becomes **Essence Salt**.
- Rewrite unique and legendary names and lore lines that mention v1 lore (Murmur, Concord, Lattice, Choir, Vel'Sari, Skrit, Kharn, Reach, Silence) so they fit v2.
- **New consumables (MECHANIC):**
  - **Gwantso Ink Draught**: removes 40 Bloom. Common, so it shows up in shops.
  - **Leadroot Tonic**: removes 20 Bloom and gives +20 Toxin resist for 3 turns. Uncommon.

## Crew (Grey Mare)
| v1 NPC | v2 role and race |
|---|---|
| Ysolde Vane | Pilot, **Akma** defector. Ran from the Court and won't say why |
| Rivet | Engineer, **Castrani**. Moonborn in ancestral armor; reveres "the old machines" |
| Doc Halloran | Surgeon, **Spireborn** human. Ex-Undertier back-alley doctor, also does Bloom purges |
| Squeak | Stowaway, **Paleborn**. Escaped the pens |
| Brannoc | Quartermaster, **Legionary**. Talon veteran |
| Mother Dunna | Trader, **Gwantso**. Squid-dwarf merchant, tentacle beard, drives hard bargains |

## MECHANICS (new or changed for the lore)
1. **Bloom** (`pc.bloom`, 0–100): magic exposure.
   - Ambient gain per player turn by environment:
     | Environment | Bloom per turn |
     |---|---|
     | Undertier | 0 |
     | Spire Tier | 0 |
     | Overgrowth | 2 |
     | Exile Ark | 0 |
     | The Pale | 2 |
     | Essence Well | 3 |
   - Other sources: casting an Alchemist skill (+4); taking Essence damage (+dmg/2).
   - Gwantso take half Bloom.
   - At **50+**: Essence +10 and Accuracy -5 (the magic feeds and fogs you).
   - At **80+**: lose 1 HP per turn.
   - At **100**: **mutation**. A permanent random stat swing, one up and one down, stored in `pc.bonus`. Bloom drops to 60. Logged as "You bloom: ...".
   - After a mission, Bloom falls by half. Doc Halloran can purge it all on the ship for credits.
2. **Time pockets** (Overgrowth only): `Cell.tz` holds 1 (slow) or 2 (fast).
   - Starting a turn in a slow pocket gives -2 AP; in a fast pocket, +2 AP. This applies to enemies too.
   - Rendered as shimmering translucent domes: slow is blue, fast is gold.
3. **Keonagma: Reality Warp** (final boss). Every other enemy turn it:
   - teleports to a free tile 2–4 tiles from the player, and
   - warps reality: for 3 turns it turns a ring of tiles around the player into a random element hazard.
     | Element | Hazard |
     |---|---|
     | Fire | fire |
     | Water | water |
     | Wood | toxic spore gas |
     | Metal | electrified ground |
     | Earth | rubble walls, temporary |
   - Its attacks deal Essence damage, which raises Bloom.
