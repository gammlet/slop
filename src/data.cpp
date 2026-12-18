// VOIDHAUL - lore, races, classes, enemies and the item catalogue
#include "core.h"

Rng rng, frng;
vector<ItemDef> ITEMS; vector<int> TIERS[5];
vector<RaceDef> RACES; vector<ClassDef> CLASSES; vector<EnemyDef> ENEMIES;

const char* STAT_NAME[ST_COUNT]={"Max HP","Action Points","Accuracy","Dodge","Armor","Melee Damage","Ranged Damage","Crit Chance","Sight","Stealth","Hacking","Healing","Fire Resist","Toxin Resist","Shock Resist","Psi"};
const bool STAT_ISPCT[ST_COUNT]={0,0,0,0,0,1,1,1,0,0,0,1,1,1,1,0};
const char* DT_NAME[]={"Kinetic","Fire","Shock","Toxin","Psi","Blast"};
const char* IK_NAME[]={"Weapon","Armor","Helmet","Implant","Trinket","Medical","Drug","Grenade","Tool","Ammo","Fuel","Cybernetic"};
const char* FACTION_NAME[3]={"The Murmur","Reaver Clans","Concord Machines"};
const char* EQ_NAME[EQ_COUNT]={"Primary","Sidearm","Armor","Helmet","Implant","Implant","Trinket","Trinket","C-Arm","C-Leg","Core","Optic"};

PerkDef PERKS[P_COUNT]={
 {"None","",""},
 {"Leech","Leech","Heal 20% of all damage you deal."},
 {"Momentum","Momentum","Each kill refunds 2 AP."},
 {"Pyre","Pyre","Enemies you kill detonate, hurting those nearby."},
 {"Cinder","Cinder","Hits have a 35% chance to set the target's tile ablaze."},
 {"Arc","Arc","Hits deal +4 shock damage that arcs through water."},
 {"Ghoststep","Ghost","Once per mission, right-click a wall to step through it."},
 {"Whisperlock","Whisper","Locked doors and lockers open at your touch."},
 {"Burrower","Burrow","You can crawl through maintenance vents."},
 {"Last Breath","Lazarus","Once per mission, survive a lethal blow at 1 HP."},
 {"Hush","Hush","Your attacks make no noise."},
 {"Lance","Lance","Shots pierce and also hit whoever stands behind."},
 {"Ricochet","Ricochet","Missed shots bounce into another enemy nearby."},
 {"Mending","Mending","Regenerate 1 HP every turn."},
 {"Bile Blood","Bile","Enemies that hit you in melee are poisoned."},
 {"Spite","Spite","Reflect 30% of melee damage back at the attacker."},
 {"Gambler","Gambler","Critical chance is rolled twice."},
 {"Fleet","Fleet","Your first 2 steps each turn cost no AP."},
 {"Magpie","Magpie","Every container you open holds an extra item."},
 {"Thrift","Thrift","30% chance an attack consumes no ammo."},
 {"Fury","Fury","+50% damage while below 35% HP."},
 {"Dread","Dread","Hits have a 20% chance to make the target panic."},
 {"Filter","Filter","Immune to gas clouds."},
 {"Salamander","Salamander","Immune to fire and burning."},
 {"Mag-Anchor","Anchor","Immune to knockback and decompression."},
 {"Twin Fire","Twin","Ranged attacks fire one extra shot."},
 {"Reaper","Reaper","Melee attacks also strike every adjacent enemy."},
 {"Ram","Ram","Hits shove the target one tile away."},
 {"Headsman","Headsman","Double damage against targets under 25% HP."},
 {"Choir-Sight","Choir","Sense enemies within 8 tiles through walls."},
 {"Overclock","Overclock","+2 AP on the first turn of every mission."},
 {"Rot","Rot","Hits permanently strip 1 armor from the target."},
 {"Concuss","Concuss","Hits have a 15% chance to stun."},
 {"Stalker","Stalker","+40% damage against unaware enemies."},
 {"Triage","Triage","Healing items are 50% stronger."},
 {"Long Arm","Long-Arm","Grenades fly 2 tiles farther and burst wider."},
 {"Quickmind","Quickmind","Skill cooldowns are 1 turn shorter."},
};

SkillDef SKILLS[SK_COUNT]={
 {"-","",0,0,0,TG_SELF},
 {"Shoulder Charge","Dash up to 4 tiles into an enemy: +50% melee hit, knockback 2 and stun.",3,3,4,TG_ENEMY},
 {"Brace","Halve all damage you take until your next turn.",2,3,0,TG_SELF},
 {"Demolish","Smash an adjacent wall, door, window or prop to rubble. Hull walls breach to vacuum.",3,2,1,TG_TILE},
 {"Aimed Shot","Fire with +35 accuracy and a guaranteed critical hit.",1,2,0,TG_ENEMY},
 {"Overwatch","The first hostile that moves in your sight gets shot.",2,2,0,TG_SELF},
 {"Fan the Hammer","Fire once at every visible hostile in range (-10 accuracy).",4,3,0,TG_SELF},
 {"Remote Hack","Hack a terminal, door, locker, turret or drone from up to 7 tiles.",2,2,7,TG_TILE},
 {"Deploy Turret","Place an allied auto-turret that fights for 8 turns.",3,5,2,TG_TILE},
 {"Overload","Make a terminal, generator, barrel, turret, drone or mech explode.",3,3,7,TG_TILE},
 {"Field Patch","Heal 35% max HP and cure bleeding, burning and poison.",2,3,0,TG_SELF},
 {"Adrenal Surge","Gain 3 AP immediately.",0,4,0,TG_SELF},
 {"Toxin Cloud","Flood an area with choking gas. You are immune.",3,3,6,TG_TILE},
 {"Mind Spike","Psi damage that ignores armor and walls of flesh. May stun.",2,1,8,TG_ENEMY},
 {"Riftstep","Teleport to any visible tile within 5.",1,2,5,TG_TILE},
 {"Dominate","Turn an enemy into your puppet for 3 turns.",3,5,6,TG_ENEMY},
 {"Ground Slam","Smash the deck: 8-12 damage to every enemy within reach, and stun them.",3,4,1,TG_SELF},
 {"War Cry","Enemies within 5 panic and lose their next turn (not bosses). +2 Armor for 2 turns.",2,5,5,TG_SELF},
 {"Immovable","Brace and gain +3 Armor for 3 turns.",1,5,0,TG_SELF},
 {"Breach Bomb","Throw a charge: 14 blast damage around the target and blow open any wall there.",3,4,4,TG_TILE},
 {"Ricochet Shot","Shoot a target; the round bounces to the nearest other enemy within 4.",3,3,0,TG_ENEMY},
 {"Steady Breath","+25 Accuracy for 2 turns.",1,4,0,TG_SELF},
 {"Killshot","One shot for double damage that always crits.",3,5,0,TG_ENEMY},
 {"Quickdraw","Instantly reload and fire a free shot.",1,3,0,TG_ENEMY},
 {"Arc Discharge","10 + Hack/4 shock damage; electrifies any water around the target.",2,3,6,TG_ENEMY},
 {"Blackout","Fry machines within 6 (stunned 2 turns); organics have a 30% chance to be stunned.",3,5,6,TG_SELF},
 {"Barricade","Drop a cover crate on an empty tile within 2.",2,3,2,TG_TILE},
 {"Cloak Field","Bend light around you: cloaked for 2 turns.",2,5,0,TG_SELF},
 {"Toxin Dart","6-9 toxin damage and poison for 4 turns.",2,2,6,TG_ENEMY},
 {"Triage Field","Heal 20% max HP; allies within 3 heal 50%.",2,4,3,TG_SELF},
 {"Combat Stims","+20 Accuracy and +25% melee damage for 3 turns.",1,5,0,TG_SELF},
 {"Acid Flask","Corrosive splash: 8-12 toxin damage around the target and -3 armor.",3,3,5,TG_TILE},
 {"Psychic Scream","6 + Psi/4 psi damage to every enemy within 3; 30% stun.",3,4,3,TG_SELF},
 {"Gravity Well","Pull every enemy within 3 of a point toward it and stun them.",3,4,6,TG_TILE},
 {"Rift Swap","Swap places with a visible creature within 6; enemies are stunned.",1,3,6,TG_ENEMY},
 {"Mass Hysteria","Every visible non-boss enemy panics for 2 turns.",4,6,0,TG_SELF},
};

// ================================================================ talent trees
// {name, desc, kind, arg, value per rank, max rank, cooldown/AP/range/power% per rank (upgrades)}
#define SKN(n,d,sk) {n,d,TN_SKILL,sk,0,1,0,0,0,0}
#define UPN(n,d,sk,mr,cd,ap,rg,pw) {n,d,TN_UP,sk,0,mr,cd,ap,rg,pw}
#define STN(n,st,v,mr) {n,"",TN_STAT,st,v,mr,0,0,0,0}
#define PKN(n,pk) {n,"",TN_PERK,pk,0,1,0,0,0,0}
TNode CTREE[5][CT_N]={
 { // Breacher
  UPN("Long Charge","Shoulder Charge reaches 1 tile further per rank.",SK_CHARGE,2,0,0,1,0),
  UPN("Battering Ram","Shoulder Charge hits 25% harder per rank.",SK_CHARGE,2,0,0,0,25),
  SKN("Ground Slam","New ability: smash the deck, damaging and stunning every adjacent enemy.",SK_SLAM),
  UPN("Aftershock","Ground Slam reaches 2 tiles, hits 40% harder and recharges 1 turn faster.",SK_SLAM,1,-1,0,1,40),
  STN("Thick Skull",ST_HP,8,3), STN("Plated",ST_ARMOR,1,2),
  SKN("War Cry","New ability: a roar that makes nearby enemies panic and hardens your armor.",SK_WARCRY),
  UPN("Rallying Roar","War Cry reaches 2 tiles further, armor bonus +50%, 1 turn less cooldown.",SK_WARCRY,1,-1,0,2,50),
  STN("Brawler",ST_MDMG,10,3), PKN("Cleave",P_CLEAVE), STN("Killer Instinct",ST_CRIT,4,2), PKN("Berserker",P_BERSERK) },
 { // Deadeye
  UPN("Quick Aim","Aimed Shot recharges 1 turn faster.",SK_AIMED,1,-1,0,0,0),
  UPN("Hollow Points","Aimed Shot deals 25% more damage per rank.",SK_AIMED,2,0,0,0,25),
  SKN("Ricochet Shot","New ability: a shot that bounces into a second enemy.",SK_RICOCHET),
  UPN("Trick Angles","Ricochet bounces 2 tiles further, hits 25% harder, 1 turn less cooldown.",SK_RICOCHET,1,-1,0,2,25),
  STN("Eagle Eye",ST_ACC,5,3), STN("Hawk Sight",ST_SIGHT,1,2),
  SKN("Steady Breath","New ability: slow your breathing for a big accuracy bonus.",SK_STEADY),
  UPN("Dead Calm","Steady Breath is 50% stronger and recharges 2 turns faster.",SK_STEADY,1,-2,0,0,50),
  STN("Marksman",ST_RDMG,8,3), PKN("Double Tap",P_DOUBLE_TAP), STN("Precision",ST_CRIT,4,2), PKN("Executioner",P_EXECUTE) },
 { // Technician
  UPN("Long Range","Remote Hack reaches 2 tiles further.",SK_RHACK,1,0,0,2,0),
  UPN("Fast Exploit","Remote Hack costs 1 AP less and recharges 1 turn faster.",SK_RHACK,1,-1,-1,0,0),
  SKN("Arc Discharge","New ability: throw lightning at an enemy.",SK_ARC),
  UPN("Chain Arc","Arc Discharge hits 40% harder, reaches 1 further, 1 turn less cooldown.",SK_ARC,1,-1,0,1,40),
  STN("Code Monkey",ST_HACK,10,3), STN("Insulated",ST_RSHOCK,25,2),
  SKN("Blackout","New ability: an EMP burst that fries nearby machines.",SK_BLACKOUT),
  UPN("Total Blackout","Blackout reaches 2 tiles further, stuns harder, 1 turn less cooldown.",SK_BLACKOUT,1,-1,0,2,50),
  STN("Steady Rig",ST_ACC,4,3), PKN("Shock Rounds",P_SHOCK), STN("Overclocked Rig",ST_AP,1,1), PKN("Keymaster",P_KEYMASTER) },
 { // Corpsman
  UPN("Quick Patch","Field Patch recharges 1 turn faster.",SK_PATCH,1,-1,0,0,0),
  UPN("Deep Suture","Field Patch heals 25% more per rank.",SK_PATCH,2,0,0,0,25),
  SKN("Toxin Dart","New ability: a poisoned dart fired from range.",SK_DART),
  UPN("Neurotoxin","Toxin Dart is 50% stronger, reaches 2 further, 1 turn less cooldown.",SK_DART,1,-1,0,2,50),
  STN("Vital Reserve",ST_HP,6,3), STN("Chem Tolerance",ST_RTOX,20,2),
  SKN("Triage Field","New ability: heal yourself and every ally around you.",SK_TRIAGE),
  UPN("Field Hospital","Triage Field heals 50% more, reaches 2 further, 1 turn less cooldown.",SK_TRIAGE,1,-1,0,2,50),
  STN("Pharmacology",ST_HEAL,15,3), PKN("Regeneration",P_REGEN), STN("Steady Hands",ST_ACC,4,2), PKN("Vampiric Serum",P_VAMPIRIC) },
 { // Void-Touched
  UPN("Sharpened Mind","Mind Spike deals 25% more damage per rank.",SK_SPIKE,2,0,0,0,25),
  UPN("Far Reach","Mind Spike reaches 2 tiles further.",SK_SPIKE,1,0,0,2,0),
  SKN("Psychic Scream","New ability: a psychic shriek that hurts everything around you.",SK_SCREAM),
  UPN("Banshee","Psychic Scream hits 40% harder, reaches 1 further, 1 turn less cooldown.",SK_SCREAM,1,-1,0,1,40),
  STN("Inner Voice",ST_PSI,8,3), PKN("Void Sight",P_MURMUR_SIGHT),
  SKN("Gravity Well","New ability: collapse space to drag enemies together.",SK_GRAVITY),
  UPN("Event Horizon","Gravity Well reaches 2 further, pulls a wider area, 1 turn less cooldown.",SK_GRAVITY,1,-1,0,2,50),
  STN("Flicker",ST_DODGE,4,3), PKN("Stunning Mind",P_STUN), STN("Clarity",ST_SIGHT,1,2), PKN("Kill Rush",P_KILL_AP) },
};
TNode STREE[5][2][ST_N]={
 { { UPN("Quick Brace","Brace recharges 1 turn faster.",SK_BRACE,1,-1,0,0,0), UPN("Iron Stance","Brace costs 1 AP less.",SK_BRACE,1,0,-1,0,0),
     SKN("Immovable","New ability: brace and harden your armor for 3 turns.",SK_IMMOVABLE), STN("Bulk",ST_HP,10,2), PKN("Thorns",P_THORNS), PKN("Last Breath",P_SECOND_WIND) },
   { UPN("Swift Wreck","Demolish recharges 1 turn faster.",SK_DEMOLISH,1,-1,0,0,0), UPN("Easy Swing","Demolish costs 1 AP less.",SK_DEMOLISH,1,0,-1,0,0),
     SKN("Breach Bomb","New ability: a thrown charge that blows open walls and enemies.",SK_BREACHBOMB), STN("Heavy Hands",ST_MDMG,10,2), PKN("Grenadier",P_GRENADIER), PKN("Demolition Expert",P_EXPLODE_KILL) } },
 { { UPN("Ready","Overwatch recharges 1 turn faster.",SK_OVERWATCH,1,-1,0,0,0), UPN("Light Trigger","Overwatch costs 1 AP less.",SK_OVERWATCH,1,0,-1,0,0),
     SKN("Killshot","New ability: one shot for double damage that always crits.",SK_KILLSHOT), STN("Camouflage",ST_STEALTH,8,2), PKN("Piercing Rounds",P_PIERCE), STN("Ghillie Mind",ST_SIGHT,2,1) },
   { UPN("Fast Fingers","Fan the Hammer recharges 1 turn faster.",SK_FAN,1,-1,0,0,0), UPN("Slick Hands","Fan the Hammer costs 1 AP less.",SK_FAN,1,0,-1,0,0),
     SKN("Quickdraw","New ability: reload and fire in one motion.",SK_QUICKDRAW), STN("Nimble",ST_DODGE,5,2), PKN("Ricochet",P_RICOCHET), STN("Gunslinger's Pace",ST_AP,1,1) } },
 { { UPN("Rapid Deploy","Deploy Turret recharges 1 turn faster per rank.",SK_TURRET,2,-1,0,0,0), UPN("Heavy Turret","Turrets last 50% longer.",SK_TURRET,1,0,0,0,50),
     SKN("Barricade","New ability: drop instant cover.",SK_BARRICADE), STN("Field Armor",ST_ARMOR,1,1), PKN("Ammo Saver",P_AMMO_SAVER), PKN("Systems Tuning",P_COOLDOWN) },
   { UPN("Hot Wiring","Overload recharges 1 turn faster.",SK_OVERLOAD,1,-1,0,0,0), UPN("Meltdown","Overload deals 40% more damage per rank.",SK_OVERLOAD,2,0,0,0,40),
     SKN("Cloak Field","New ability: turn invisible for 2 turns.",SK_CLOAKFIELD), STN("Shadow",ST_STEALTH,10,2), PKN("Corrosive",P_CORROSIVE), PKN("Assassin",P_HUNTER) } },
 { { UPN("Adrenal Gland","Adrenal Surge recharges 1 turn faster per rank.",SK_ADRENAL,2,-1,0,0,0), UPN("Overdrive","Adrenal Surge gives +1 more AP.",SK_ADRENAL,1,0,0,0,34),
     SKN("Combat Stims","New ability: a cocktail of accuracy and fury.",SK_STIMS), STN("Bedside Manner",ST_HEAL,15,2), PKN("Toxic Blood",P_TOXBLOOD), STN("Iron Will",ST_HP,15,1) },
   { UPN("Vent Control","Toxin Cloud recharges 1 turn faster.",SK_TOXCLOUD,1,-1,0,0,0), UPN("Dense Fumes","Toxin Cloud is 50% thicker and reaches 1 further.",SK_TOXCLOUD,1,0,0,1,50),
     SKN("Acid Flask","New ability: a corrosive splash that melts armor.",SK_ACID), STN("Fire Ward",ST_RFIRE,25,2), PKN("Incendiary",P_INCENDIARY), PKN("Fireproof",P_FIRE_IMMUNE) } },
 { { UPN("Quick Fold","Riftstep recharges 1 turn faster.",SK_BLINK,1,-1,0,0,0), UPN("Deep Fold","Riftstep reaches 2 tiles further.",SK_BLINK,1,0,0,2,0),
     SKN("Rift Swap","New ability: trade places with any creature you can see.",SK_SWAP), STN("Elusive",ST_DODGE,6,2), PKN("Fleet",P_FLEET), STN("Rift Engine",ST_AP,1,1) },
   { UPN("Dominion","Dominate recharges 1 turn faster per rank.",SK_DOMINATE,2,-1,0,0,0), UPN("Puppet Master","Dominate lasts 1 turn longer and reaches 2 further.",SK_DOMINATE,1,0,0,2,34),
     SKN("Mass Hysteria","New ability: every visible enemy panics.",SK_HYSTERIA), STN("Psi Surge",ST_PSI,10,2), STN("Cruel Insight",ST_CRIT,5,2), PKN("Mind Shatter",P_EXECUTE) } },
};
#undef SKN
#undef UPN
#undef STN
#undef PKN

const char* LORE_MAIN=
"In 3141 the Concord of Bright Worlds held a thousand systems together through the Lattice: a web of jump-gates "
"tuned by the minds of the Vel'Sari choristers. Then the choristers began to hear something singing back.\n\n"
"They called it the Murmur. Within a year the Lattice went dark, the Concord devoured itself in panic, and the Murmur "
"came through the quiet places between the gates, wearing whoever it caught.\n\n"
"It is 3317. The Shattered Reach is a graveyard of derelicts, rogue Concord security grids and Reaver clans picking "
"at the bones. You captain the Grey Mare, a salvage cutter with a cracked reactor and debts to everyone.\n\n"
"Somewhere past the third gate, the Murmur has a heart. Get rich first. Then go and stop it singing.";
const char* LORE_ENDING=
"The Choir Mother comes apart like wet paper and, for the first time in two hundred years, the Reach goes silent.\n\n"
"Not peaceful. Just silent. The Reavers will still raid, the Concord grids will still hunt, and somebody will still owe "
"somebody money. But the dead stay dead now.\n\nThe Grey Mare drifts home on fumes. You are, against all odds, alive.";

static void S(int* a,int st,int v){ a[st]=v; }

// ================================================================ races & classes
static void BuildRacesClasses(){
  RACES.clear(); CLASSES.clear();
  RaceDef r;
  r=RaceDef(); r.name="Driftborn"; r.tag="Human spacer stock";
  r.lore="Born between ports on ore-haulers and colony arks, Driftborn are the stubborn majority of the Reach. They survived the Silence by never staying anywhere long enough for the Murmur to learn their names.";
  r.trait="Adaptable: +15% XP. +5 Accuracy."; S(r.flat,ST_ACC,5); r.sprite=SP_HUMAN; RACES.push_back(r);

  r=RaceDef(); r.name="Kharn"; r.tag="Void-dwarf of the asteroid holds";
  r.lore="Squat, dense-boned miners who carved fortress-holds into the asteroid belts long before the Concord. Kharn mag-boots are bolted to their bones at age seven. When the Lattice fell they sealed their holds and drank recycled air for a century.";
  r.trait="Anchored: immune to knockback and decompression. +25% HP, +1 Armor, -1 Sight.";
  S(r.pct,ST_HP,25); S(r.flat,ST_ARMOR,1); S(r.flat,ST_RTOX,20); S(r.flat,ST_SIGHT,-1); S(r.flat,ST_DODGE,-5); r.perks={P_ANCHOR}; r.sprite=SP_KHARN; RACES.push_back(r);

  r=RaceDef(); r.name="Skrit"; r.tag="Rat-thrall, escaped slave caste";
  r.lore="The Concord bred the Skrit from lab rats to clean reactor vents and carry what humans would not. They still wear the servitude collars, now filed down into jewellery. Small, fast, and very hard to kill in the dark.";
  r.trait="Vent-runner: crawl through vents. +1 AP, +15 Dodge, +15 Stealth, -20% HP.";
  S(r.pct,ST_HP,-20); S(r.flat,ST_DODGE,15); S(r.flat,ST_STEALTH,15); S(r.flat,ST_AP,1); S(r.flat,ST_RTOX,30); r.vent=true; r.perks={P_VENTCRAWL}; r.sprite=SP_SKRIT; RACES.push_back(r);

  r=RaceDef(); r.name="Vel'Sari"; r.tag="Glass-skinned choristers";
  r.lore="Their translucent skin shows the lattice of nerves beneath. The Vel'Sari once sang the jump-gates open, and it was their song the Murmur answered. Most of the Reach blames them. Most of them agree.";
  r.trait="Choir-blooded: +15 Psi, +2 Sight, +5 Hacking, -10% HP.";
  S(r.flat,ST_PSI,15); S(r.flat,ST_SIGHT,2); S(r.flat,ST_HACK,5); S(r.pct,ST_HP,-10); r.sprite=SP_VEL; RACES.push_back(r);

  r=RaceDef(); r.name="Chassis"; r.tag="Mechborn, minds in iron";
  r.lore="Concord veterans uploaded into salvage frames when their bodies gave out. The upload was supposed to be temporary. Nobody remembers how to reverse it, and the Chassis have stopped asking.";
  r.trait="Machine: immune to gas, poison and bleeding. Healing items 50% weaker. +2 Armor, -30% Shock Resist.";
  S(r.flat,ST_ARMOR,2); S(r.flat,ST_RSHOCK,-30); S(r.flat,ST_RTOX,100); S(r.flat,ST_HEAL,-50); r.mech=true; r.perks={P_GAS_IMMUNE}; r.sprite=SP_CHASSIS; RACES.push_back(r);

  r=RaceDef(); r.name="Gorvak"; r.tag="Pit-born gladiator stock";
  r.lore="Horned, hulking, and bred for the fighting pits of the old Concord pleasure-moons. When the moons went dark, the Gorvak walked out of the arenas and nobody was brave enough to stop them.";
  r.trait="Pit-fighter: melee hits shove enemies. +15% HP, +30% Melee, -10 Accuracy, -10 Stealth.";
  S(r.pct,ST_HP,15); S(r.flat,ST_MDMG,30); S(r.flat,ST_ACC,-10); S(r.flat,ST_STEALTH,-10); r.perks={P_KNOCKBACK}; r.sprite=SP_GORVAK; RACES.push_back(r);

  ClassDef c;
  c=ClassDef(); c.name="Breacher"; c.tag="Door-kicker, shock trooper"; c.col=Color{196,70,52,255};
  c.lore="Breachers go through the door first because somebody has to. Heavy armor, short barrels, and a deep faith in momentum.";
  S(c.flat,ST_HP,15); S(c.flat,ST_ARMOR,1); S(c.flat,ST_MDMG,15); S(c.flat,ST_ACC,-5); c.skill=SK_CHARGE;
  c.sub[0].name="Juggernaut"; c.sub[0].desc="Becomes a wall. Brace halves damage; immune to knockback."; c.sub[0].skill=SK_BRACE; S(c.sub[0].flat,ST_HP,10); S(c.sub[0].flat,ST_ARMOR,1); c.sub[0].perk=P_ANCHOR;
  c.sub[1].name="Wrecker"; c.sub[1].desc="Turns walls into doors. Demolish anything adjacent; hits shove."; c.sub[1].skill=SK_DEMOLISH; S(c.sub[1].flat,ST_MDMG,15); c.sub[1].perk=P_KNOCKBACK;
  c.kit={{"Reaver Scattergun",1},{"Reaver Pipe Wrench",1},{"Reaver Flak Vest",1},{"Med-Patch",2},{"Frag Grenade Mk I",2},{"Standard Breach Charge",1}};
  CLASSES.push_back(c);

  c=ClassDef(); c.name="Deadeye"; c.tag="Marksman and duelist"; c.col=Color{214,170,70,255};
  c.lore="Ammunition is expensive in the Reach. Deadeyes are the ones who stopped wasting it.";
  S(c.flat,ST_ACC,15); S(c.flat,ST_CRIT,5); S(c.flat,ST_RDMG,10); S(c.flat,ST_HP,-5); c.skill=SK_AIMED;
  c.sub[0].name="Sniper"; c.sub[0].desc="Patient death. Overwatch, +2 Sight, bonus damage on unaware targets."; c.sub[0].skill=SK_OVERWATCH; S(c.sub[0].flat,ST_SIGHT,2); S(c.sub[0].flat,ST_RDMG,10); c.sub[0].perk=P_HUNTER;
  c.sub[1].name="Pistolero"; c.sub[1].desc="Fast hands. Fan the Hammer hits every visible foe; lucky crits."; c.sub[1].skill=SK_FAN; S(c.sub[1].flat,ST_DODGE,8); c.sub[1].perk=P_LUCKY;
  c.kit={{"Concord-issue Marksman Rifle",1},{"Concord-issue Service Revolver",1},{"Reaver Padded Jacket",1},{"Med-Patch",2},{"Smoke Grenade Mk I",1}};
  CLASSES.push_back(c);

  c=ClassDef(); c.name="Technician"; c.tag="Hacker, saboteur, engineer"; c.col=Color{90,190,220,255};
  c.lore="Every derelict is a machine, and every machine has a back door. Technicians fight with the ship itself.";
  S(c.flat,ST_HACK,25); S(c.flat,ST_ACC,5); c.skill=SK_RHACK;
  c.sub[0].name="Engineer"; c.sub[0].desc="Builds allies. Deploys auto-turrets; containers yield extra loot."; c.sub[0].skill=SK_TURRET; S(c.sub[0].flat,ST_ARMOR,1); c.sub[0].perk=P_SCAVENGER;
  c.sub[1].name="Saboteur"; c.sub[1].desc="Breaks things loudly, kills quietly. Overload electronics; silent attacks."; c.sub[1].skill=SK_OVERLOAD; S(c.sub[1].flat,ST_STEALTH,10); c.sub[1].perk=P_SILENT;
  c.kit={{"Concord-issue Carbine",1},{"Reaver Shock Baton",1},{"Reaver Padded Jacket",1},{"Reaver Comms Rig",1},{"Standard Hacking Spike",1},{"Med-Patch",1},{"EMP Grenade Mk I",1}};
  CLASSES.push_back(c);

  c=ClassDef(); c.name="Corpsman"; c.tag="Field medic and chemist"; c.col=Color{120,196,110,255};
  c.lore="Corpsmen keep people alive in places designed to kill them, and know exactly which chemicals do the opposite.";
  S(c.flat,ST_HEAL,30); S(c.flat,ST_RTOX,20); S(c.flat,ST_HP,5); c.skill=SK_PATCH;
  c.sub[0].name="Surgeon"; c.sub[0].desc="Keeps going. Adrenal Surge for +3 AP; healing items +50%."; c.sub[0].skill=SK_ADRENAL; S(c.sub[0].flat,ST_HEAL,20); c.sub[0].perk=P_MEDIC;
  c.sub[1].name="Chemist"; c.sub[1].desc="Weaponised air. Toxin Cloud at range; immune to gas."; c.sub[1].skill=SK_TOXCLOUD; S(c.sub[1].flat,ST_RTOX,30); c.sub[1].perk=P_GAS_IMMUNE;
  c.kit={{"Concord-issue Needle Pistol",1},{"Reaver Combat Knife",1},{"Reaver Hazard Suit",1},{"Trauma Kit",2},{"Med-Patch",3},{"Gas Grenade Mk I",1}};
  CLASSES.push_back(c);

  c=ClassDef(); c.name="Void-Touched"; c.tag="Psion who heard the song"; c.col=Color{160,112,240,255};
  c.lore="They listened to the Murmur and came back. Mostly. The song left something behind that bends minds and space.";
  S(c.flat,ST_PSI,20); S(c.flat,ST_HP,-5); S(c.flat,ST_SIGHT,1); c.skill=SK_SPIKE;
  c.sub[0].name="Riftwalker"; c.sub[0].desc="Folds space. Riftstep teleport; once per mission walk through a wall."; c.sub[0].skill=SK_BLINK; S(c.sub[0].flat,ST_DODGE,10); c.sub[0].perk=P_PHASE;
  c.sub[1].name="Mindbreaker"; c.sub[1].desc="Owns minds. Dominate enemies; hits cause panic."; c.sub[1].skill=SK_DOMINATE; S(c.sub[1].flat,ST_PSI,10); c.sub[1].perk=P_FEARSOME;
  c.kit={{"Concord-issue Psi Focus",1},{"Reaver Ritual Sickle",1},{"Reaver Scavenger Coat",1},{"Med-Patch",2},{"Psi-Salt (Cut)",1}};
  CLASSES.push_back(c);
}

// ================================================================ enemies
static void BuildEnemies(){
  ENEMIES.clear();
  auto E=[](string n,int f,int hp,int ap,int acc,int dod,int arm,bool mel,int a,int b,int rng_,int apc,int sh,int aoe,int dt,int spr,int xp,int fl,int sight,string d){
    EnemyDef e{n,f,hp,ap,acc,dod,arm,mel,a,b,rng_,apc,sh,aoe,dt,spr,xp,fl,sight,d}; ENEMIES.push_back(e); };
  E("Husk",F_MURMUR,22,4,70,0,0,true,4,7,1,2,1,0,DT_KIN,SP_HUSK,12,0,7,"A crewman the Murmur wore out. It still hums the song.");
  E("Spitter",F_MURMUR,16,4,62,10,0,false,3,6,6,2,1,0,DT_TOX,SP_SPITTER,14,0,7,"Its throat became a bile gland. It aims for the eyes.");
  E("Bloater",F_MURMUR,34,3,60,0,1,true,4,6,1,2,1,0,DT_KIN,SP_BLOATER,18,EF_EXPLODE,6,"A walking gas sac. Burst it far from yourself.");
  E("Stalker",F_MURMUR,20,7,76,25,0,true,5,9,1,2,1,0,DT_KIN,SP_STALKER,20,0,8,"Long limbs, no face, very fast.");
  E("Choir Wretch",F_MURMUR,24,4,70,5,0,false,5,8,7,2,1,0,DT_PSI,SP_WRETCH,20,0,8,"A Vel'Sari the song took whole. Its voice hurts.");
  E("The Brood Mother",F_MURMUR,170,5,76,0,3,true,10,16,1,2,1,0,DT_KIN,SP_BROOD,160,EF_BOSS|EF_SPAWNER,9,"The Murmur's womb. Husks crawl from its belly.");
  E("Reaver Thug",F_REAVER,26,5,65,5,1,true,5,8,1,2,1,0,DT_KIN,SP_THUG,12,0,8,"Clan muscle with a pipe and bad intentions.");
  E("Reaver Gunner",F_REAVER,22,5,65,5,1,false,4,7,8,2,2,0,DT_KIN,SP_GUNNER,15,0,9,"Fires in bursts. Usually from behind cover.");
  E("Reaver Scatter",F_REAVER,24,5,60,5,1,false,3,5,4,2,4,0,DT_KIN,SP_SCATTER,15,0,8,"Sawn-off scattergun. Close the distance at your peril.");
  E("Reaver Pyro",F_REAVER,28,4,65,0,2,false,4,7,3,3,1,1,DT_FIRE,SP_PYRO,18,EF_IGNITE,7,"Burns everything. Keep it away from the gas.");
  E("Reaver Warlord",F_REAVER,150,6,76,10,3,false,5,9,8,2,3,0,DT_KIN,SP_CHIEF,150,EF_BOSS,9,"Clan chief in stolen Concord plate.");
  E("Sentry Drone",F_MACHINE,16,5,70,20,0,false,3,6,6,2,1,0,DT_SHOCK,SP_DRONE,14,EF_FLY|EF_MACHINE|EF_NODOOR|EF_HACKABLE,8,"Hover-drone still enforcing a curfew from 3141.");
  E("Security Turret",F_MACHINE,30,4,70,0,3,false,4,7,9,2,2,0,DT_KIN,SP_TURRET,16,EF_STATIC|EF_MACHINE|EF_HACKABLE,9,"Ceiling-mounted. Hack it and it is yours.");
  E("Warden Mech",F_MACHINE,80,4,70,0,5,false,8,13,7,3,1,1,DT_BLAST,SP_MECH,40,EF_MACHINE,8,"A riot-control walker with a grenade cannon.");
  E("Hunter-Killer",F_MACHINE,34,6,80,15,2,true,6,10,1,2,1,0,DT_KIN,SP_HUNTER,24,EF_MACHINE,9,"Blade-limbed Concord assassin frame.");
  E("Warden Prime",F_MACHINE,180,5,76,0,6,false,9,14,8,3,2,1,DT_BLAST,SP_PRIME,160,EF_MACHINE|EF_BOSS,9,"The grid's last commander. It remembers the Concord fondly.");
  E("Decoy Beacon",F_MACHINE,12,0,0,0,0,false,0,0,0,9,0,0,DT_KIN,SP_DECOY,0,EF_STATIC|EF_MACHINE,0,"Screams on every frequency.");
  E("Auto-Turret",F_MACHINE,26,4,75,0,2,false,4,7,8,2,2,0,DT_KIN,SP_AUTOTURRET,0,EF_STATIC|EF_MACHINE,9,"Friendly. Probably.");
  E("Survivor",F_REAVER,20,4,60,10,0,false,3,6,6,2,1,0,DT_KIN,SP_HUMAN,0,0,8,"Someone who hid when the others started humming.");
}

// ================================================================ items
static ItemDef& NI(const string& name,int kind,int tier,int icon,int value){
  ItemDef d; d.id=(int)ITEMS.size(); d.name=name; d.kind=kind; d.tier=std::max(0,std::min(4,tier)); d.icon=icon; d.value=std::max(1,value);
  ITEMS.push_back(d); return ITEMS.back();
}

struct WB{ const char* n; bool melee; int dmin,dmax,range,ap,mag,acc,shots,aoe,dt,noise,icon,val; const char* fl; };
static const WB WBASE[]={
 {"Shiv",true,3,6,1,1,0,10,1,0,DT_KIN,1,SP_I_BLADE,15,"Sharpened hull plating wrapped in tape."},
 {"Combat Knife",true,4,7,1,2,0,10,1,0,DT_KIN,1,SP_I_BLADE,25,"Concord boarding knife."},
 {"Shock Baton",true,4,7,1,2,0,5,1,0,DT_SHOCK,2,SP_I_BLADE,35,"Riot baton. Still holds a charge."},
 {"Pipe Wrench",true,5,9,1,2,0,0,1,0,DT_KIN,3,SP_I_BLADE,20,"Every mechanic's second-favourite tool."},
 {"Chain Cleaver",true,8,13,1,3,0,-5,1,0,DT_KIN,4,SP_I_BLADE,60,"Mining chain-blade, refitted for meat."},
 {"Breaching Hammer",true,10,16,1,3,0,-10,1,0,DT_KIN,5,SP_I_BLADE,70,"Built for bulkheads. Works on skulls."},
 {"Mono-Katana",true,9,14,1,2,0,5,1,0,DT_KIN,1,SP_I_BLADE,110,"Monomolecular edge. Hum of a dead age."},
 {"Ritual Sickle",true,5,9,1,2,0,5,1,0,DT_PSI,1,SP_I_BLADE,45,"Choir-cult blade. It cuts thought, too."},
 {"Rivet Pistol",false,3,6,6,2,8,5,1,0,DT_KIN,6,SP_I_PISTOL,20,"Converted rivet gun. Loud, cheap, reliable."},
 {"Service Revolver",false,6,10,7,2,6,5,1,0,DT_KIN,8,SP_I_PISTOL,45,"Concord officer's sidearm."},
 {"Needle Pistol",false,3,5,6,1,12,5,1,0,DT_TOX,2,SP_I_PISTOL,40,"Fires toxin flechettes. Quiet."},
 {"Machine Pistol",false,2,4,5,2,18,0,3,0,DT_KIN,7,SP_I_PISTOL,50,"Three-round burst, mostly in the right direction."},
 {"Vent Sweeper",false,2,5,6,2,24,0,3,0,DT_KIN,7,SP_I_RIFLE,60,"SMG made for crawlspaces."},
 {"Carbine",false,5,8,8,2,20,5,1,0,DT_KIN,8,SP_I_RIFLE,70,"Short Concord rifle. Workhorse of the Reach."},
 {"Assault Rifle",false,5,9,9,3,30,0,2,0,DT_KIN,9,SP_I_RIFLE,95,"Two-round burst, long reach."},
 {"Marksman Rifle",false,10,15,12,3,8,15,1,0,DT_KIN,9,SP_I_RIFLE,110,"Long-barrel precision rifle."},
 {"Rail Rifle",false,14,22,14,4,4,20,1,0,DT_KIN,10,SP_I_ENERGY,180,"Magnetic slug thrower. Punches through bulkheads."},
 {"Heavy Repeater",false,4,8,8,4,60,-10,4,0,DT_KIN,12,SP_I_HEAVY,150,"Belt-fed. Every shot a prayer."},
 {"Scattergun",false,3,6,4,2,6,0,4,0,DT_KIN,9,SP_I_SHOTGUN,45,"Pump scattergun. The Reaver handshake."},
 {"Boarding Shotgun",false,4,7,3,3,4,0,5,0,DT_KIN,10,SP_I_SHOTGUN,75,"Corridor-clearing slab of steel."},
 {"Flamer",false,4,8,3,3,10,10,1,1,DT_FIRE,6,SP_I_HEAVY,90,"Promethium projector. Lights up the room."},
 {"Arc Projector",false,6,10,5,3,8,5,1,0,DT_SHOCK,6,SP_I_ENERGY,100,"Lightning in a box. Loves water."},
 {"Plasma Caster",false,9,14,8,3,6,5,1,0,DT_FIRE,8,SP_I_ENERGY,140,"Spits stars. Melts plate."},
 {"Bile Launcher",false,5,8,6,3,5,0,1,1,DT_TOX,5,SP_I_HEAVY,85,"Lobs Murmur bile in glass shells."},
 {"Grenade Launcher",false,8,14,9,4,3,0,1,2,DT_BLAST,12,SP_I_HEAVY,160,"Drum-fed. Indoors this is a bad idea."},
 {"Nail Driver",false,4,7,5,2,16,0,2,0,DT_KIN,5,SP_I_PISTOL,55,"Construction nailer with the safety ground off."},
 {"Psi Focus",false,6,10,7,2,0,10,1,0,DT_PSI,0,SP_I_PSI,90,"A shard of choir-glass that sharpens hate into force."},
};
struct WP{ const char* n; int tier, dmgPct, acc, magPct, crit, valPct, perkMode; const char* fl; };
static const WP WPRE[]={
 {"Scrap",0,-15,-5,0,0,50,0,"Held together by hope."},
 {"Rusted",0,-5,-10,-20,0,60,0,"Pitted and sticky, but it fires."},
 {"Reaver",1,10,-5,0,0,100,0,"Clan-modded: louder, angrier."},
 {"Concord-issue",1,0,10,0,0,110,0,"Pre-Silence military stock."},
 {"Kharn-forged",2,20,0,0,3,170,0,"Kharn smiths overbuild everything."},
 {"Halvard",2,10,5,50,5,180,0,"Halvard Arms: extended feed, match grade."},
 {"Murmur-touched",3,15,0,0,5,240,2,"It is warm. It should not be warm."},
 {"Overclocked",3,30,-5,-25,5,250,0,"Running far past every safety limit."},
 {"Prototype",3,15,5,0,5,280,1,"Black-lab work. Unlisted features."},
 {"Relic",4,40,10,25,10,400,3,"A masterwork from the Concord's golden age."},
};
static const int RPERKS[]={P_INCENDIARY,P_SHOCK,P_PIERCE,P_RICOCHET,P_DOUBLE_TAP,P_SILENT,P_AMMO_SAVER,P_KILL_AP,P_CORROSIVE,P_STUN,P_EXECUTE,P_HUNTER,P_EXPLODE_KILL,P_LUCKY};
static const int MPERKS[]={P_VAMPIRIC,P_CLEAVE,P_KNOCKBACK,P_STUN,P_EXECUTE,P_BERSERK,P_FEARSOME,P_KILL_AP,P_CORROSIVE,P_HUNTER};
static const int UPERKS[]={P_VAMPIRIC,P_CORROSIVE,P_FEARSOME,P_BERSERK};

struct AB{ const char* n; int armor,dodge,hp,stealth,xs,xv,icon,val; const char* fl; };
static const AB ABASE[]={
 {"Padded Jacket",1,3,0,3,-1,0,SP_I_ARMOR,20,"Quilted spacer jacket."},
 {"Flak Vest",2,0,5,0,-1,0,SP_I_ARMOR,35,"Ceramic plates in a canvas vest."},
 {"Scavenger Coat",1,2,0,5,ST_SIGHT,1,SP_I_ARMOR,40,"Long coat with a hundred pockets."},
 {"Hazard Suit",1,0,0,0,ST_RTOX,30,SP_I_ARMOR,50,"Sealed hazmat suit. Smells of rubber."},
 {"Void Suit",2,-3,0,0,ST_RFIRE,20,SP_I_ARMOR,60,"EVA suit with micro-meteor weave."},
 {"Ballistic Weave",2,4,0,2,-1,0,SP_I_ARMOR,70,"Flexible bodysuit of layered polymer."},
 {"Plated Rig",3,-4,10,-3,-1,0,SP_I_ARMOR,80,"Steel plates strapped over everything."},
 {"Riot Plate",4,-6,10,-5,-1,0,SP_I_ARMOR,110,"Concord riot armor. Heavy as guilt."},
 {"Chitin Mail",3,0,5,0,ST_RTOX,15,SP_I_ARMOR,100,"Grown from Murmur carapace. Do not ask."},
 {"Exo-Frame",3,-2,15,-5,ST_MDMG,15,SP_I_ARMOR,160,"Powered loader frame with armor bolted on."},
};
struct HB{ const char* n; int st,v,st2,v2,val; const char* fl; };
static const HB HBASE[]={
 {"Rebreather Mask",ST_RTOX,20,ST_ARMOR,0,25,"Filters most of the worst air."},
 {"Visor Cap",ST_ACC,5,ST_ARMOR,0,30,"Targeting visor on a cap."},
 {"Combat Helm",ST_ARMOR,1,ST_HP,5,35,"Plain Concord helmet."},
 {"Night-Eye Hood",ST_SIGHT,2,ST_STEALTH,3,50,"Low-light optics, dark cloth."},
 {"Psi-Damper",ST_PSI,6,ST_RSHOCK,10,55,"Choir-glass circlet. Hums faintly."},
 {"Comms Rig",ST_HACK,10,ST_ACC,2,45,"Headset with intrusion suite."},
 {"Skull Plate",ST_ARMOR,1,ST_HP,10,60,"Bolted directly to bone."},
 {"Hunter's Hood",ST_STEALTH,8,ST_CRIT,3,55,"Worn by Reach bounty hunters."},
};
struct APf{ const char* n; int tier, armor, stat, v, pctHP, perkMode, valPct; };
static const APf APRE[]={
 {"Scrap",0,-1,-1,0,0,0,50},{"Patched",0,0,ST_DODGE,-2,0,0,60},{"Reaver",1,0,ST_MDMG,5,0,0,100},
 {"Concord-issue",1,0,ST_DODGE,3,0,0,110},{"Kharn-forged",2,2,-1,0,0,0,170},{"Insulated",2,0,ST_RFIRE,25,0,0,160},
 {"Sealed",2,0,ST_RTOX,30,0,0,160},{"Murmur-grown",3,0,-1,0,10,2,240},{"Prototype",3,1,-1,0,0,1,260},{"Relic",4,3,-1,0,15,0,400},
};
static const int APERKS[]={P_THORNS,P_TOXBLOOD,P_SECOND_WIND,P_ANCHOR,P_FIRE_IMMUNE,P_REGEN,P_FLEET,P_GAS_IMMUNE};

struct IB{ const char* n; int st,v; bool pct; int perk; };
static const IB IBASE[]={
 {"Ocular Lens",ST_ACC,4,false,P_MURMUR_SIGHT},{"Reflex Wiring",ST_DODGE,3,false,P_FLEET},{"Dermal Mesh",ST_ARMOR,1,false,P_THORNS},
 {"Cardiac Pump",ST_HP,5,true,P_REGEN},{"Myomer Bundle",ST_MDMG,6,false,P_BERSERK},{"Targeting Coprocessor",ST_RDMG,6,false,P_LUCKY},
 {"Synaptic Booster",ST_CRIT,3,false,P_OVERCLOCK},{"Night Retina",ST_SIGHT,1,false,P_HUNTER},{"Silent Tendons",ST_STEALTH,4,false,P_VENTCRAWL},
 {"Neural Jack",ST_HACK,6,false,P_KEYMASTER},{"Medi-Gland",ST_HEAL,10,false,P_MEDIC},{"Ash Lungs",ST_RFIRE,10,false,P_FIRE_IMMUNE},
 {"Liver Filter",ST_RTOX,10,false,P_GAS_IMMUNE},{"Grounded Spine",ST_RSHOCK,10,false,P_ANCHOR},{"Psi Node",ST_PSI,4,false,P_COOLDOWN},
};
static const char* ROMAN[]={"I","II","III","IV"};

void BuildItems(){
  ITEMS.clear(); ITEMS.reserve(1200);
  const int NWB=sizeof(WBASE)/sizeof(WB), NWP=sizeof(WPRE)/sizeof(WP);
  // ---- weapons: bases x makers
  for(int p=0;p<NWP;p++) for(int b=0;b<NWB;b++){
    const WB& w=WBASE[b]; const WP& f=WPRE[p];
    ItemDef& d=NI(string(f.n)+" "+w.n,IK_WEAPON,f.tier,w.icon,w.val*f.valPct/100);
    d.melee=w.melee; d.dmin=std::max(1,w.dmin*(100+f.dmgPct)/100); d.dmax=std::max(d.dmin,w.dmax*(100+f.dmgPct)/100);
    d.range=w.range; d.ap=w.ap; d.mag=w.mag? std::max(1,w.mag*(100+f.magPct)/100):0; d.acc=w.acc+f.acc; d.shots=w.shots; d.aoe=w.aoe; d.dt=w.dt; d.noise=w.noise;
    d.flat[ST_CRIT]=f.crit;
    uint32_t h=Hash(b,p*31+7);
    if(f.perkMode==1) d.perk = w.melee? MPERKS[h%10] : RPERKS[h%14];
    if(f.perkMode==2) d.perk = UPERKS[h%4];
    if(f.perkMode==3) d.perk = w.melee? MPERKS[(h>>3)%10] : RPERKS[(h>>3)%14];
    d.desc=string(w.fl)+" "+f.fl;
  }
  // ---- unique weapons
  struct UQ{ const char* n; int base,dmg,acc,perk; const char* fl; };
  static const UQ UQS[]={
   {"Widow's Lament",15,30,15,P_EXECUTE,"The rifle that ended the Halvard succession."},
   {"Gutterking",3,60,0,P_KNOCKBACK,"A Skrit uprising was won with this wrench."},
   {"Saint Ossa's Mercy",10,40,10,P_VAMPIRIC,"The plague-saint's needle gun. It drinks for you."},
   {"Choirbreaker",26,50,10,P_FEARSOME,"Cut from the first gate-choir's own glass."},
   {"Last Word",9,40,10,P_LUCKY,"Six chambers, six epitaphs engraved."},
   {"Ninth Circle",20,40,0,P_EXPLODE_KILL,"The Reaver Pyre-Cult's holy flamer."},
   {"Kharn Doomhammer",5,50,0,P_CLEAVE,"Every hold-king of Kharn has swung it once."},
   {"Silk",6,40,10,P_KILL_AP,"So sharp it cuts the moment as well."},
   {"Rat King's Tooth",0,80,10,P_HUNTER,"Filed from a servitude collar."},
   {"Stormcaller",21,40,0,P_STUN,"Its last owner was struck by it nineteen times."},
   {"Lanceheart",16,30,10,P_PIERCE,"Fires through three bulkheads, or men."},
   {"Gravedigger",19,40,0,P_KNOCKBACK,"Clears corridors. Fills graves."},
   {"Bilemother's Kiss",23,50,0,P_CORROSIVE,"Loaded with something that eats armor."},
   {"Thousand Teeth",17,30,5,P_AMMO_SAVER,"Somehow never runs dry."},
   {"Quiet Contract",13,30,10,P_SILENT,"Assassins' guild carbine. Hush."},
   {"Ember Psalm",22,40,5,P_INCENDIARY,"Its plasma sings when it burns."},
   {"Twinned Sorrow",11,30,5,P_DOUBLE_TAP,"Two widows paid for this pistol."},
   {"Nailgod",25,60,5,P_RICOCHET,"Nails rebound with malicious intent."},
   {"Red Harvest",4,40,0,P_VAMPIRIC,"The chain never quite gets clean."},
   {"Debt Collector",18,40,0,P_KILL_AP,"Every barrel a final notice."},
   {"Sky-Splitter",24,40,5,P_GRENADIER,"Breached the Ceres dome in 3202."},
   {"Hymn of Static",2,60,5,P_SHOCK,"Crackles with old Concord hymns."},
   {"Sister Knife",1,50,15,P_BERSERK,"Twin of a knife lost in the Silence."},
   {"Old Concord Standard",14,35,10,P_LUCKY,"Carried at the last parade of the Bright Worlds."},
  };
  for(auto& u:UQS){
    const WB& w=WBASE[u.base]; ItemDef& d=NI(u.n,IK_WEAPON,4,w.icon,w.val*5);
    d.melee=w.melee; d.dmin=w.dmin*(100+u.dmg)/100; d.dmax=w.dmax*(100+u.dmg)/100; d.range=w.range+(w.melee?0:1); d.ap=w.ap;
    d.mag=w.mag? w.mag*3/2:0; d.acc=w.acc+u.acc; d.shots=w.shots; d.aoe=w.aoe; d.dt=w.dt; d.noise=w.noise; d.perk=u.perk; d.flat[ST_CRIT]=10;
    d.desc=string("Unique. ")+u.fl;
  }
  // ---- armor
  for(int p=0;p<10;p++) for(int b=0;b<10;b++){
    const AB& a=ABASE[b]; const APf& f=APRE[p];
    ItemDef& d=NI(string(f.n)+" "+a.n,IK_ARMOR,f.tier,a.icon,a.val*f.valPct/100);
    d.flat[ST_ARMOR]=std::max(0,a.armor+f.armor); d.flat[ST_DODGE]=a.dodge; d.flat[ST_HP]=a.hp; d.flat[ST_STEALTH]=a.stealth;
    if(a.xs>=0) d.flat[a.xs]+=a.xv; if(f.stat>=0) d.flat[f.stat]+=f.v; d.pct[ST_HP]=f.pctHP;
    uint32_t h=Hash(b+100,p);
    if(f.perkMode==1) d.perk=APERKS[h%8]; if(f.perkMode==2) d.perk=P_REGEN;
    d.desc=a.fl;
  }
  // ---- helmets
  for(int p=0;p<10;p++) for(int b=0;b<8;b++){
    const HB& a=HBASE[b]; const APf& f=APRE[p];
    ItemDef& d=NI(string(f.n)+" "+a.n,IK_HELM,f.tier,SP_I_HELM,a.val*f.valPct/100);
    int mul=100+f.tier*25;
    d.flat[a.st]+=std::max(1,a.v*mul/100); if(a.v2) d.flat[a.st2]+=a.v2*mul/100;
    if(f.armor>0) d.flat[ST_ARMOR]+=f.armor/2+ (f.tier>=4?1:0);
    if(f.stat>=0) d.flat[f.stat]+=f.v/2;
    uint32_t h=Hash(b+200,p);
    if(f.perkMode==1) d.perk=APERKS[h%8]; if(f.perkMode==2) d.perk=P_MURMUR_SIGHT;
    d.desc=a.fl;
  }
  // ---- implants: 3 lines x 15 bases x Mk I-IV
  const char* LINES[3]={"Civilian","Military","Black-Lab"};
  for(int l=0;l<3;l++) for(int b=0;b<15;b++) for(int mk=1;mk<=4;mk++){
    const IB& ib=IBASE[b];
    int tier=std::min(4,(mk-1)/2+l + ((l==2&&mk==4)?1:0));
    ItemDef& d=NI(string(LINES[l])+" "+ib.n+" Mk "+ROMAN[mk-1],IK_IMPLANT,tier,SP_I_IMPLANT,(int)(30*mk*(1+l*0.4f)));
    int v = ib.st==ST_SIGHT? (mk+1)/2 + (l==2?1:0) : (ib.st==ST_ARMOR? (mk+1)/2+(l>=1?1:0)-1+1 : ib.v*mk*(10+l*3)/10);
    if(ib.st==ST_ARMOR) v=std::max(1,(mk+l)/2);
    if(ib.pct) d.pct[ib.st]=v; else d.flat[ib.st]=v;
    if(l==1) d.flat[ST_HP]+=mk*2;
    if(l==2){ d.pct[ST_HP]-=5; if(mk==4) d.perk=ib.perk; }
    d.desc = l==0? "Licensed hospital-grade cybernetics." : l==1? "Concord military augmentation, serial filed off." : "Unlicensed black-lab work. Side effects are a feature.";
  }
  // ---- trinkets: stat charms
  struct TS_{ int st; const char* w; int v[3]; bool pct; };
  static const TS_ TSS[]={
   {ST_HP,"Vigor",{5,10,15},true},{ST_ACC,"Aim",{3,6,10},false},{ST_DODGE,"Evasion",{3,6,10},false},{ST_ARMOR,"Iron",{1,1,2},false},
   {ST_MDMG,"Butchery",{5,10,15},false},{ST_RDMG,"Ballistics",{5,10,15},false},{ST_CRIT,"Ruin",{3,6,10},false},{ST_SIGHT,"Far Sight",{1,1,2},false},
   {ST_STEALTH,"Silence",{4,8,12},false},{ST_HACK,"Cipher",{5,10,15},false},{ST_HEAL,"Mending",{10,20,30},false},{ST_PSI,"the Choir",{3,6,10},false},
  };
  struct CR{ const char* n; int st,v,tb; };
  static const CR CRS[]={{"Charm",ST_DODGE,2,0},{"Data-Shard",ST_HACK,3,0},{"Bone Fetish",ST_MDMG,3,0},{"Saint's Medal",ST_HEAL,5,1}};
  const char* MAG[3]={"Minor ","","Greater "};
  for(int c=0;c<4;c++) for(int s=0;s<12;s++) for(int m=0;m<3;m++){
    const TS_& t=TSS[s]; const CR& cr=CRS[c];
    ItemDef& d=NI(string(MAG[m])+cr.n+" of "+t.w,IK_TRINKET,std::min(4,m+cr.tb),SP_I_TRINKET,25+m*35+c*5);
    if(t.pct) d.pct[t.st]=t.v[m]; else d.flat[t.st]=t.v[m];
    d.flat[cr.st]+=cr.v;
    d.desc="A small comfort carried by spacers. Some swear it works.";
  }
  // ---- artifacts: every perk in three forms
  for(int p=1;p<P_COUNT;p++){
    const PerkDef& pk=PERKS[p];
    { ItemDef& d=NI(string(pk.noun)+" Relic",IK_TRINKET,3,SP_I_RELIC,180); d.perk=p; d.desc="Recovered from a Concord vault. It changes how you fight."; }
    { ItemDef& d=NI(string(pk.noun)+" Graft",IK_IMPLANT,3,SP_I_IMPLANT,200); d.perk=p; d.flat[ST_HP]=3; d.desc="Black-lab graft built around a single obsession."; }
    { ItemDef& d=NI(string(pk.noun)+" Sigil",IK_TRINKET,4,SP_I_RELIC,320); d.perk=p; d.pct[ST_HP]=-10; d.flat[ST_CRIT]=5; d.flat[ST_ACC]=5; d.desc="Murmur script etched in bone. Power, at a price: -10% HP."; }
  }
  // ---- cybernetics: replacement limbs and organs with an active ability (keys 1-4 in missions)
  { const char* MKN[4]={"Mk I","Mk II","Mk III","Saint-Grade"};
    struct CB{ int ab; const char* n; int st; int v; bool pct; int ico; };
    static const CB CBS[]={
      {CA_PUNCH,"Piston Arm",ST_MDMG,6,false,SP_I_CARM},{CA_GRAPPLE,"Grapple Arm",ST_ACC,3,false,SP_I_CARM},{CA_LASH,"Mono-Lash Arm",ST_MDMG,4,false,SP_I_CARM},{CA_CANNON,"Cannon Arm",ST_RDMG,5,false,SP_I_CARM},
      {CA_DASH,"Dash Servos",ST_DODGE,3,false,SP_I_CLEG},{CA_LEAP,"Jump-Jack Legs",ST_DODGE,2,false,SP_I_CLEG},{CA_SPRINT,"Sprint Tendons",ST_STEALTH,3,false,SP_I_CLEG},
      {CA_OVERCLOCK,"Overclock Heart",ST_HP,4,true,SP_I_CCORE},{CA_NANOHEAL,"Nanite Heart",ST_HEAL,8,false,SP_I_CCORE},{CA_PULSE,"Tesla Core",ST_RFIRE,5,false,SP_I_CCORE},
      {CA_THERMAL,"Thermal Optic",ST_SIGHT,1,false,SP_I_COPTIC},{CA_SMARTLINK,"Smart-Link Optic",ST_ACC,4,false,SP_I_COPTIC},{CA_CLOAK,"Ghost Optic",ST_STEALTH,4,false,SP_I_COPTIC}};
    for(const CB& cb:CBS) for(int mk=1;mk<=4;mk++){
      const CyberDef& c=CYBER[cb.ab];
      ItemDef& d=NI(string(cb.n)+" "+MKN[mk-1],IK_CYBER,mk,cb.ico,90*mk+40*mk*mk);
      d.cslot=c.slot; d.ab=cb.ab; d.power=mk; d.dur=std::max(1,c.cd-(mk-1)/2);
      int v=cb.st==ST_SIGHT? (mk+1)/2 : cb.v*mk/2+cb.v/2; if(cb.pct) d.pct[cb.st]=v; else d.flat[cb.st]=v;
      if(mk==4) d.flat[ST_HP]+=6;
      d.desc= mk==4? "Pre-Collapse cyberware from a Concord saint's reliquary. Nobody makes these any more."
            : c.slot==0? "Surgical replacement arm. The old one goes in a jar, if you want it."
            : c.slot==1? "Replacement legs with ceramic joints. Rattles a little on stairs."
            : c.slot==2? "Your heart is now a machine. It does not skip beats, it schedules them."
            : "A replacement eye with more opinions than the old one.";
    }
    // passive cyberware: pure stat boosts, no ability
    struct CP{ int slot; const char* n; int st; int v[3]; bool pct; int ico; };
    static const CP CPS[]={
      {0,"Titanium Forearm",ST_MDMG,{5,10,16},false,SP_I_CARM},{0,"Gyro-Stabilised Arm",ST_RDMG,{5,10,16},false,SP_I_CARM},{0,"Carbon Knuckles",ST_CRIT,{2,4,7},false,SP_I_CARM},
      {1,"Titanium Femur",ST_HP,{5,10,15},true,SP_I_CLEG},{1,"Shock-Absorber Knees",ST_DODGE,{3,6,10},false,SP_I_CLEG},{1,"Silent Soles",ST_STEALTH,{4,8,12},false,SP_I_CLEG},
      {2,"Ceramic Ribcage",ST_ARMOR,{1,2,3},false,SP_I_CCORE},{2,"Second Heart",ST_HP,{8,14,20},true,SP_I_CCORE},{2,"Filter Lungs",ST_RTOX,{15,30,50},false,SP_I_CCORE},
      {3,"Targeting Lens",ST_ACC,{4,8,12},false,SP_I_COPTIC},{3,"Wide-Band Eye",ST_SIGHT,{1,2,3},false,SP_I_COPTIC},{3,"Code-Reader Eye",ST_HACK,{6,12,20},false,SP_I_COPTIC}};
    const char* QN[3]={"Salvaged ","","Military "};
    for(const CP& cp:CPS) for(int q=0;q<3;q++){
      ItemDef& d=NI(string(QN[q])+cp.n,IK_CYBER,q,cp.ico,40+q*70);
      d.cslot=cp.slot; d.ab=CA_NONE; if(cp.pct) d.pct[cp.st]=cp.v[q]; else d.flat[cp.st]=cp.v[q];
      d.desc="Passive cyberware. No tricks, just a better body part.";
    }
  }
  // ---- medical
  struct MD{ const char* n; int heal,tier,val; const char* fl; };
  static const MD MDS[]={{"Gauze Roll",8,0,10,"Stops bleeding. Mostly."},{"Med-Patch",15,0,25,"Adhesive nano-patch."},{"Trauma Kit",30,1,55,"Field surgery in a pouch."},{"Nanite Injector",50,2,110,"Rebuilds tissue in seconds."},{"Saint's Draught",100,3,220,"Plague-saint's miracle tincture."}};
  for(auto& m:MDS){ ItemDef& d=NI(m.n,IK_MED,m.tier,SP_I_MED,m.val); d.power=m.heal; d.stack=5; d.desc=m.fl; }
  // ---- drugs
  struct DG{ const char* n; int buff,p,dur; const char* fl; };
  static const DG DGS[]={{"Jolt",-1,2,0,"Military stimulant. +AP now."},{"Focus",B_ACC,15,3,"Narrows the world to the crosshair."},{"Rage",B_MDMG,30,3,"Gorvak pit-drug. Red mist in a vial."},
    {"Ghost",B_CLOAK,1,2,"Skin goes dull and cold. Hard to see."},{"Ironhide",B_ARMOR,3,3,"Hardens skin into horn."},{"Antitox",B_RTOX,50,4,"Cures poison and stiffens the lungs."},
    {"Coolant Gel",B_RFIRE,50,4,"Smear on. Cures burns."},{"Regen Serum",B_REGEN,3,5,"Accelerated healing over time."},{"Psi-Salt",B_PSI,15,4,"Crystallised choir-tears. Sharpens the mind."},{"Clarity",B_SIGHT,3,4,"Removes stun. Widens the eyes."}};
  const char* GR[3]={"Cut","Pure","Military"};
  for(auto& g:DGS) for(int q=0;q<3;q++){
    ItemDef& d=NI(string(g.n)+" ("+GR[q]+")",IK_DRUG,q+ (q==2?1:0),SP_I_DRUG,20+q*30);
    d.sub=g.buff; d.power = g.buff==-1? g.p+q : g.p*(2+q)/2; d.dur=g.dur+q; d.stack=5; d.desc=g.fl;
  }
  // ---- ammo & fuel
  { ItemDef& d=NI("Ammo Pack (S)",IK_AMMO,0,SP_I_AMMO,15); d.power=12; d.stack=10; d.desc="Mixed rounds, loose."; }
  { ItemDef& d=NI("Ammo Pack (M)",IK_AMMO,1,SP_I_AMMO,30); d.power=25; d.stack=10; d.desc="A brick of universal cartridges."; }
  { ItemDef& d=NI("Ammo Pack (L)",IK_AMMO,2,SP_I_AMMO,55); d.power=50; d.stack=10; d.desc="Concord ammo crate, still sealed."; }
  { ItemDef& d=NI("Fuel Cell",IK_FUEL,1,SP_I_FUEL,40); d.power=1; d.stack=5; d.desc="Use aboard the ship for +1 jump fuel."; }
  // ---- grenades
  static const char* GN[]={"Frag Grenade","Incendiary Grenade","EMP Grenade","Gas Grenade","Smoke Grenade","Flashbang","Cryo Grenade","Void Charge","Cluster Bomb","Shock Grenade"};
  static const char* GF[]={"Shrapnel in a can.","Spreads burning gel.","Fries machines and drones.","Releases toxic gas.","Blocks line of sight.","Stuns the living.","Freezes and extinguishes.","Collapses space: pulls everything in.","Scatters bomblets.","Electrifies; deadly near water."};
  for(int g=0;g<10;g++) for(int mk=1;mk<=4;mk++){
    ItemDef& d=NI(string(GN[g])+" Mk "+ROMAN[mk-1],IK_GRENADE,mk-1,SP_I_GREN,20+mk*20); d.sub=g; d.power=mk; d.stack=5; d.desc=GF[g];
  }
  // ---- tools
  static const char* TN[]={"Breach Charge","Hacking Spike","Lockpick Set","Cutter Torch","Motion Scanner","Decoy Beacon","Deployable Cover","Turret Kit","Med Drone","Proximity Mine"};
  static const char* TF[]={"Blows a hole in an adjacent wall or door.","Guaranteed hack on an adjacent device.","Opens a locked door or locker.","Cuts open a locked door.","Reveals all hostiles for several turns.","Lures enemies away.","Drops a cover crate next to you.","Deploys an allied auto-turret.","Hovering medic: heals you over time.","Explodes when an enemy steps on it."};
  const char* TG_[3]={"Salvaged","Standard","Military"};
  for(int t=0;t<10;t++) for(int q=0;q<3;q++){
    ItemDef& d=NI(string(TG_[q])+" "+TN[t],IK_TOOL,q+ (q==2?1:0),SP_I_TOOL,30+q*30+t*3); d.sub=t; d.power=q+1; d.stack=3; d.desc=TF[t];
  }
  for(int i=0;i<5;i++) TIERS[i].clear();
  for(auto& d:ITEMS) TIERS[d.tier].push_back(d.id);
}

void BuildData(){ BuildRacesClasses(); BuildEnemies(); BuildItems(); }

int FindItem(const string& name){ for(auto& d:ITEMS) if(d.name==name) return d.id; return -1; }
Inst MakeInst(int id,int n){ Inst i; i.id=id; i.n=n; if(id>=0) i.mag=ITEMS[id].mag; return i; }
// rarity: Common (grey), Uncommon (green), Rare (blue), Epic (purple), Legendary (gold)
Color TierColor(int t){ switch(t){ case 0: return {150,152,160,255}; case 1: return {110,214,96,255}; case 2: return {86,160,255,255}; case 3: return {190,110,255,255}; default: return {255,190,60,255}; } }

Inst RandomLoot(int maxTier,int faction){
  maxTier=std::max(0,std::min(4,maxTier));
  int roll=rng.range(1,100);
  if(roll<=18) return MakeInst(FindItem(rng.chance(70)?"Ammo Pack (S)":"Ammo Pack (M)"));
  int tier=0; int r2=rng.range(1,100);
  int w[5]={40,32,18,8,2};
  for(int t=0;t<5;t++){ if(t>maxTier) break; if(r2<=w[t]){ tier=t; break; } r2-=w[t]; tier=std::min(t+1,maxTier); }
  // consumables weighted up
  for(int tries=0;tries<40;tries++){
    int id=TIERS[tier][rng.next()%TIERS[tier].size()]; const ItemDef& d=ITEMS[id];
    bool cons = d.kind>=IK_MED;
    if(roll<=60 && !cons) continue;
    if(faction==F_MURMUR && d.name.find("Murmur")==string::npos && rng.chance(8)) continue;
    return MakeInst(id, d.kind==IK_AMMO?1:1);
  }
  return MakeInst(TIERS[tier][rng.next()%TIERS[tier].size()]);
}

static string Sgn(int v){ return v>=0? "+"+std::to_string(v) : std::to_string(v); }
string ItemStatText(const ItemDef& d){
  string s;
  if(d.kind==IK_WEAPON){
    s+= string(d.melee?"Melee":"Ranged")+"  "+DT_NAME[std::max(0,std::min(5,d.dt))]+"\n";
    s+= "Damage "+std::to_string(d.dmin)+"-"+std::to_string(d.dmax)+(d.shots>1? " x"+std::to_string(d.shots):"")+"\n";
    s+= "AP cost "+std::to_string(d.ap)+(d.melee?"":"   Range "+std::to_string(d.range))+"\n";
    if(d.mag) s+="Magazine "+std::to_string(d.mag)+"   "; if(d.acc) s+="Accuracy "+Sgn(d.acc); s+="\n";
    if(d.aoe) s+="Blast radius "+std::to_string(d.aoe)+"\n";
  }
  for(int i=0;i<ST_COUNT;i++){
    if(d.flat[i]) s+=string(STAT_NAME[i])+" "+Sgn(d.flat[i])+(STAT_ISPCT[i]?"%":"")+"\n";
    if(d.pct[i]) s+=string(STAT_NAME[i])+" "+Sgn(d.pct[i])+"%\n";
  }
  if(d.kind==IK_MED) s+="Heals "+std::to_string(d.power)+" HP. Cures bleeding.\n";
  if(d.kind==IK_DRUG){ static const char* BN[]={"Accuracy","Melee damage","Cloak","Armor","Regeneration","Psi","Toxin resist","Fire resist","Sight"};
    if(d.sub<0) s+="+"+std::to_string(d.power)+" AP immediately.\n"; else if(d.sub<B_COUNT) s+=string(BN[d.sub])+" +"+std::to_string(d.power)+(d.sub==B_CLOAK?"":"")+" for "+std::to_string(d.dur)+" turns.\n"; }
  if(d.kind==IK_GRENADE) s+="Throw range 6. Power "+std::to_string(d.power)+".\n";
  if(d.kind==IK_TOOL) s+="Grade "+std::to_string(d.power)+".\n";
  if(d.kind==IK_AMMO) s+="+"+std::to_string(d.power)+" rounds.\n";
  if(d.kind==IK_CYBER){ s+=string("Fits the ")+CSLOT_NAME[std::max(0,std::min(3,d.cslot))]+" slot\n";
    if(d.ab){ const CyberDef& c=CYBER[d.ab]; s+=string("ACTIVE [")+std::to_string(d.cslot+1)+"] "+c.name+": "+c.desc+"\n"; s+="AP "+std::to_string(c.ap)+"   Cooldown "+std::to_string(d.dur)+"   Power Mk "+std::to_string(d.power)+"\n"; } }
  if(d.perk) s+=string("* ")+PERKS[d.perk].name+": "+PERKS[d.perk].desc+"\n";
  return s;
}

const char* CSLOT_NAME[4]={"C-Arm","C-Leg","Core","Optic"};
CyberDef CYBER[CA_COUNT]={
  {"-","-","",0,0,0,TG_SELF,0},
  {"Dash","Dash","Burst in a straight line over 3-6 open tiles.",1,3,6,TG_TILE,1},
  {"Jump-Jack","Leap","Jump onto any open tile within 3-4, over cover and gaps. Landing stuns and hurts adjacent enemies.",2,4,4,TG_TILE,1},
  {"Sprint","Sprnt","Your next 3-6 steps cost no AP.",0,4,0,TG_SELF,1},
  {"Piston Punch","Punch","Hit an adjacent enemy for heavy damage and knock them back 2. On a wall or object: smash through it.",2,3,1,TG_TILE,0},
  {"Grapple Line","Grapl","Harpoon a visible enemy within 5-8 and reel them to your feet, stunned.",1,3,8,TG_ENEMY,0},
  {"Mono-Lash","Lash","Whip a monofilament wire through every adjacent enemy. Causes bleeding.",2,3,0,TG_SELF,0},
  {"Arm Cannon","Cannn","Fire a shell from your forearm: blast radius 1 within 6 tiles.",3,4,6,TG_TILE,0},
  {"Overclock","Ovrck","Gain 2-4 AP now. Costs 3 HP.",0,4,0,TG_SELF,2},
  {"Nanite Flush","Heal","Heal 28-52% HP and purge burning, poison and bleeding.",1,5,0,TG_SELF,2},
  {"Tesla Pulse","Pulse","Shock and stun everything within 2 tiles. Electrifies water.",2,4,0,TG_SELF,2},
  {"Thermal Sweep","Therm","See every living thing through walls for 3-6 turns.",1,5,0,TG_SELF,3},
  {"Smart-Link","Link","A guided shot: +40-70 accuracy and a guaranteed critical.",0,3,0,TG_ENEMY,3},
  {"Ghost Weave","Ghost","Bend light around you: cloaked for 1-2 turns.",1,5,0,TG_SELF,3},
};
const char* ENV_NAME[ENV_COUNT]={"Derelict Hull","Cryo Vault","Overgrown Bio-Lab","Foundry Deck","Reaver Scrapyard","Reactor Ring"};
const char* RT_NAME[RT_COUNT]={"Corridor","Crew Quarters","Mess Hall","Cargo Bay","Medbay","Laboratory","Engine Room","Bridge","Armory","Hydroponics"};
const char* ENV_DESC[ENV_COUNT]={
  "Cold steel corridors. Nothing special, which is what should worry you.",
  "Frost on every surface and meltwater on the floor. Shock weapons love it here.",
  "Something grew in here. Toxic spores and burst canisters everywhere.",
  "Molten light, fuel barrels and steam pipes. Bring a fire extinguisher, or a lighter.",
  "Junk walls and scrap barricades. Lots of cover, lots of crates.",
  "Red alarm lights and live terminals. The reactor hums under your boots."};
