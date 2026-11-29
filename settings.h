#ifndef __FEATURE_SETTINGS_H
#define __FEATURE_SETTINGS_H	

#define ADD_LEVEL_CAP 1
	#define RARE_CANDY_IGNORE_LVL_CAP 1
	#define DAY_CARE_LVL_CAP 1

#define DISABLE_EVS 1

#define ADD_INFINITE_RARE_CANDY 1
	#define ITEM_INFINITE_CANDY 622
	#define REGIT_INFINITE_CANDY 34

#define ADD_INFINITE_REPEL 0
	#define ITEM_INFINITE_REPEL 623
	#define REGIT_INFINITE_REPEL 35

#define REPEL_SHAKING_GRASS 1

#define REMOVE_LOCATION_LIMIT 1

#define PERFECT_TRAINERS 1
	// Hack PokeLobby: EV de entrenador leidos de un fichero de la ROM (ver Patches/Base/Trainers.cpp)
	#define TRAINER_EVS 1
	#define TRAINER_EVS_FILE "pokelobby_evs.bin"

// Hack PokeLobby (PokeLobbyLauncher#149): evoluciones de las formas regionales por especie + forma (Patches/Base/FormEvolutions.cpp)
#define FORM_EVOLUTIONS 1
	// 0 = Pikachu, Exeggcute, Cubone, Koffing... NO evolucionan a su forma regional (depende de la region en los juegos). 1 = siempre la regional (sustituye la evolucion base)
	#define FORM_EVOLUTIONS_BASE_TO_REGIONAL 0

// Hack PokeLobby (PokeLobbyLauncher#148): ids de objeto por encima de 638 (megapiedras de Leyendas Z-A, etapa B). Patches/Base/ItemExpansion.cpp/.S
#define EXPAND_ITEM_IDS 1
	// Al cambiar ITEM_MAX_ID, PW2Builder NO recompila Patches/Base/ItemExpansion.S: haz `touch Patches/Base/*.S Patches/Base/*.cpp` (o borra Builder/build/ItemExpansion*.o) y comprueba
	// el Base.dll con tools/montaje/verifica-base.py. Un .S viejo dejaba la reserva de la mochila (ovl 142) en el tamano de otro maximo y los ids nuevos escribian fuera (mochila en negro, t2h/t2i).
	#define ITEM_MAX_ID 682

// Hack PokeLobby (PokeLobbyLauncher#149): objetos de cambio de forma regional, uno por region (Patches/Base/FormChangeItems.cpp/.S).
// Se usan desde la mochila sobre un Pokemon: de la forma normal (o de otra region) a la de la region del objeto y, si ya esta en ella, de vuelta a la normal.
// Necesita ADD_INFINITE_RARE_CANDY (comparte los ganchos de la lista de Pokemon) y EXPAND_ITEM_IDS.
#define FORM_CHANGE_ITEMS 1
	#define ITEM_FORM_FIRST 679   // Alola 679, Galar 680, Hisui 681, Paldea 682
	#define FORM_ITEM_CONSUMED 1  // 1 = se gasta una unidad al usarlo; 0 = ilimitado (no se gasta)

#define DYNAMIC_SPEED 1
	#define DYNAMIC_SPEED_DEBUG 0	

#define GEN6_CRIT 1

// Hack PokeLobby (issue-82, Gen 9): el contador de sueno no se reinicia al cambiar de Pokemon (Gen 5: se reinicia)
#define GEN9_SLEEP_KEEP 1

// Hack PokeLobby (issue-82, Gen 9): Proteccion y similares en cadena: probabilidad 1/3 por uso consecutivo (Gen 5: 1/2)
#define GEN9_PROTECT_CHAIN 1

// Hack PokeLobby (issue-82, Gen 9): las gemas suben el dano x1,3 (Gen 5: x1,5)
#define GEN9_GEM_BOOST 1

// Hack PokeLobby (issue-82, Gen 9): la quemadura quita 1/16 de los PS maximos por turno (Gen 5: 1/8)
#define GEN9_BURN_DAMAGE 1
// Ataques que atrapan (Atadura, Torbellino, Acoso...): 1/8 de los PS maximos por turno y 1/6 con Banda Atadura,
// como desde la 6.a gen. (Gen 5: 1/16 y 1/8). PokeLobbyLauncher#112.
#define GEN9_BIND_DAMAGE 1

// Hack PokeLobby (issue-82, Gen 9): la paralisis reduce la Velocidad a la mitad (Gen 5: a un cuarto)
#define GEN9_PARALYSIS_SPEED 1

// Hack PokeLobby (issue-82, Gen 9): la confusion te hace pegarte a ti mismo con probabilidad 33 % (Gen 5: 50 %)
#define GEN9_CONFUSION_CHANCE 1

// Hack PokeLobby (issue-82, Gen 9): Frio Polar tiene 20 % de precision base si lo usa un Pokemon que no es de tipo Hielo (30 % si lo es)
#define GEN9_SHEER_COLD_ACCURACY 1

#define WEATHER_ABILITY_TURNS 5 // 255 means infinite turns

#define SNOW_WEATHER 1
// PokeLocke: nieve sin dano como en Gen 9 (decision de Poxi, 2026-11-30; el 14-11 habia decidido que el granizo siguiera haciendo 1/16)
#define SNOW_NO_DAMAGE 1
// PokeLocke: drenar con cualquier categoria de ataque (Canon Batidor)
#define DRAIN_ANY_CATEGORY 1

#define GRASS_IMMUNE_TO_POWDER 1
#define ELECTRIC_IMMUNE_TO_PARALYSIS 1
#define GHOST_IGNORES_TRAPS 1

#define ADD_MEGA_EVOLUTION 1

#define ADD_FAIRY_TYPE 1
	#define UPDATE_OLD_FAIRY_POKEMON 1
	#define UPDATE_OLD_FAIRY_MOVES 1

#define LIBRARY_LOAD_DEBUG 0

#define EXPAND_ABILITIES 1
	#define GEN9_INTIMIDATE_INTERACTIONS 1
	#define GEN7_LIGHTNING_ROD 1
	#define GEN6_KEEN_EYE 1
	#define GEN9_ILLUMINATE 1
	#define GEN6_TRACE 1
	#define GEN8_SOUNDPROOF 1
	#define GEN7_NORMALIZE 1
	#define GEN6_FRISK 1
	#define GEN7_WEAK_ARMOR 1
	#define GEN8_MOODY 1
	#define GEN6_OVERCOAT 1
	#define GEN7_INFILTRATOR 1
	#define GEN7_PRANKSTER 1
	#define GEN9_PROTEAN 1
	#define GEN6_GALE_WINGS 0
	#define GEN7_SYMBIOSIS_GEMS 0
	#define SYMBIOSIS_DEBUG 0
	#define GEN6_PARENTAL_BOND 0
	#define EMERGENCY_EXIT_DEBUG 0
	#define BERSERK_DEBUG 0
	#define GEN7_DISGUISE 0
	#define GEN9_BATTLE_BOND 1
	#define GEN9_INTREPID_SWORD 1
	#define GEN9_DAUNTLESS_SHIELD 1
    #define CHAMPIONS_UNSEEN_FIST 1
    #define GEN8_TRANSISTOR 0
	#define ANGER_SHELL_DEBUG 0
	#define COMMANDER_DEBUG 0
	#define NEUTRALIZE_PARADOX_ABILITIES 1
	#define PARADOX_DEBUG 0

#define EXPAND_ITEMS 1

#define EXPAND_MOVES 1
	#define FIRST_BATTLE_ANIMATION_ID 561
	#define BATTLE_ANIMATIONS_COUNT 115
	#define FIRST_NEW_MOVE FIRST_BATTLE_ANIMATION_ID + BATTLE_ANIMATIONS_COUNT
	#define GEN6_FELL_STINGER 0
	#define GEN6_KINGS_SHIELD 0

#define EXPAND_FIELD_EFFECTS (EXPAND_ABILITIES || EXPAND_MOVES || EXPAND_ITEMS)
	#define TERRAIN_ABILITY_TURNS 5 // 255 means infinite turns
#define TERRAIN_GEN7_DMG 0
	#define ELECTRIC_TERRAIN_MOVE_ANIM 351
	#define GRASSY_TERRAIN_MOVE_ANIM 312
	#define MISTY_TERRAIN_MOVE_ANIM 54
	#define PSYCHIC_TERRAIN_MOVE_ANIM 505
	#define MAX_SIDE_EFFECT_AMOUNT 16 // 16 is the maximum in the current implementation

#define UPDATE_OLD_MOVES (EXPAND_ABILITIES || EXPAND_MOVES || EXPAND_ITEMS)

// VARIABLES
#define LVL_CAP_VAR 16415

// MESSAGE IDs
// Game Text - File 6
#define BAG_ITEMUSED_MSGID 63
#define BAG_REPELEND_MSGID 64
// Game Text - File 19
#define BATTLE_ASSAULTVEST_MSGID 201
#define BATTLE_ELECTRIC_TERRAIN_MSGID 202
#define BATTLE_GRASSY_TERRAIN_MSGID 203
#define BATTLE_MISTY_TERRAIN_MSGID 204
#define BATTLE_PSYCHIC_TERRAIN_MSGID 205
#define BATTLE_TERRAIN_END_MSGID 206
#define BATTLE_PRIMORDIAL_SEA_MSGID 207
#define BATTLE_PRIMORDIAL_SEA_END_MSGID 208
#define BATTLE_PRIMORDIAL_SEA_IMMUNE_MSGID 209
#define BATTLE_DESOLATE_LAND_MSGID 210
#define BATTLE_DESOLATE_LAND_END_MSGID 211
#define BATTLE_DESOLATE_LAND_IMMUNE_MSGID 212
#define BATTLE_DELTA_STREAM_MSGID 213
#define BATTLE_DELTA_STREAM_END_MSGID 214
#define BATTLE_DELTA_STREAM_RESISTANCE_MSGID 215
#define BATTLE_BLADE_FORME_MSGID 216
#define BATTLE_SHIELD_FORME_MSGID 217
#define BATTLE_SHIELDS_DOWN_INACTIVE_MSGID 218
#define BATTLE_SHIELDS_DOWN_ACTIVE_MSGID 219
#define BATTLE_PERISH_BODY_MSGID 220
#define BATTLE_NEUTRALIZING_GAS_START_MSGID 221
#define BATTLE_NEUTRALIZING_GAS_END_MSGID 222
#define BATTLE_CURIOUS_MEDICINE_MSGID 223
#define BATTLE_WIND_POWER_MSGID 224
#define BATTLE_BELCH_MSGID 225
#define BATTLE_STICKY_WEB_USE_MSGID 226
#define BATTLE_STICKY_WEB_REMOVE_MSGID 228
#define BATTLE_ION_DELUGE_MSGID 230
#define BATTLE_CRAFTY_SHIELD_USE_MSGID 231
#define BATTLE_POWDER_EXPLODE_MSGID 233
// Hack PokeLobby (lote 2), fichero 19
#define BATTLE_AURORA_VEIL_MSGID 234 // +0 equipo propio, +1 equipo rival
#define BATTLE_TIDY_UP_MSGID 236
// Hack PokeLobby (lote 4), fichero 19
#define BATTLE_FAIRY_LOCK_MSGID 237
#define BATTLE_COURT_CHANGE_MSGID 238
#define BATTLE_HAPPY_HOUR_MSGID 239
#define BATTLE_TEATIME_MSGID 240
// Game Text - File 18
#define BATTLE_CLEARAMULET_MSGID 878
#define BATTLE_ELECTRIC_TERRAIN_STATUS_MSGID 1159
#define BATTLE_MISTY_TERRAIN_STATUS_MSGID 1162
#define BATTLE_AROMA_VEIL_MSGID 1165
#define BATTLE_FLOWER_VEIL_MSGID 1168
#define BATTLE_SWEET_VEIL_MSGID 1171
#define BATTLE_SYMBIOSIS_MSGID 1174
#define BATTLE_DARK_AURA_MSGID 1177
#define BATTLE_FAIRY_AURA_MSGID 1180
#define BATTLE_AURA_BREAK_MSGID 1183
#define BATTLE_SCHOOLING_ACTIVE_MSGID 1186
#define BATTLE_SCHOOLING_INACTIVE_MSGID 1189
#define BATTLE_DISGUISE_MSGID 1192
#define BATTLE_BATTLE_BOND_MSGID 1195
#define BATTLE_POWER_CONSTRUCT_MSGID 1198
#define BATTLE_BALL_FETCH_MSGID 1201
#define BATTLE_QUICK_DRAW_MSGID 1204
#define BATTLE_AS_ONE_MSGID 1207
#define BATTLE_VESSEL_OF_RUIN_MSGID 1210
#define BATTLE_SWORD_OF_RUIN_MSGID 1213
#define BATTLE_TABLETS_OF_RUIN_MSGID 1216
#define BATTLE_BEADS_OF_RUIN_MSGID 1219
#define BATTLE_ORICHALCUM_PULSE_MSGID 1222
#define BATTLE_HADRON_ENGINE_MSGID 1225
#define BATTLE_MEGA_RING_MSGID 1228
#define BATTLE_MEGA_EVOLVE_MSGID 1231
#define BATTLE_BOOSTER_ENERGY_MSGID 1234
#define BATTLE_PARADOX_BOOST_MSGID 1237
#define BATTLE_UPDATED_FRISK_MSGID 1252
#define BATTLE_MAT_BLOCK_MSGID 1259
#define BATTLE_STICKY_WEB_EFFECT_MSGID 1262
#define BATTLE_EXTRA_TYPE_MSGID 1265
#define BATTLE_TOPSY_TURVY_MSGID 1268
#define BATTLE_CRAFTY_SHIELD_EFFECT_MSGID 1271
#define BATTLE_ELECTRIFY_MSGID 1274
#define BATTLE_POWDER_MSGID 1277
#define BATTLE_LASER_FOCUS_MSGID 1280
// Hack PokeLobby (lote 2). 1283-1285 reservados para Burn Up (upstream). Cada mensaje de fichero 18 son 3 variantes (propio, salvaje, enemigo)
#define BATTLE_BURN_UP_MSGID 1283
#define BATTLE_SALT_CURE_START_MSGID 1286
#define BATTLE_SALT_CURE_DAMAGE_MSGID 1289
#define BATTLE_SYRUP_BOMB_START_MSGID 1292
#define BATTLE_TAR_SHOT_START_MSGID 1295
#define BATTLE_THROAT_CHOP_FAIL_MSGID 1298
#define BATTLE_SHED_TAIL_MSGID 1301
// Hack PokeLobby (lote 3)
#define BATTLE_BEAK_BLAST_MSGID 1304
#define BATTLE_SHELL_TRAP_MSGID 1307
// Hack PokeLobby (lote 4), fichero 18 (3 variantes cada uno)
#define BATTLE_CHILLY_RECEPTION_MSGID 1310
#define BATTLE_POWER_SHIFT_MSGID 1313
#define BATTLE_CORROSIVE_GAS_MSGID 1316
#define BATTLE_INSTRUCT_MSGID 1319
#define BATTLE_METEOR_BEAM_MSGID 1322
#define BATTLE_DOUBLE_SHOCK_MSGID 1325
#define BATTLE_NOT_TWICE_MSGID 1328
#define BATTLE_REVIVED_MSGID 3 // mensaje original del juego: Pokemon revivido

// SCRIPTS
#define BAG_ITEMUSED_SCRIPT 10144
#define BAG_REPELEND_SCRIPT 10130

// ANIMATIONS
#define PRIMORDIAL_SEA_ANIM 616
#define DESOLATE_LAND_ANIM 619
#define DELTA_STREAM_ANIM 615

#endif
