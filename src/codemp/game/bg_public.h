/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2013 - 2015, OpenJK contributors
Copyright (C) 2026, ModernJK contributors

This file is part of the OpenJK source code.

OpenJK is free software; you can redistribute it and/or modify it
under the terms of the GNU General Public License version 2 as
published by the Free Software Foundation.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, see <http://www.gnu.org/licenses/>.
===========================================================================
*/

#pragma once

// bg_public.h -- definitions shared by both the server game and client game modules

// because games can change separately from the main system version, we need a
// second version that must match between game and cgame

#include <optional>

#include <shared/qcommon/q_sound.h>
#include <shared/qcommon/q_spine_correction.h>

#include "bg_weapons.h"
#include "anims.h"
#include "bg_vehicles.h"

// these two defs are shared now because we do clientside ent parsing
inline constexpr int MAX_SPAWN_VARS = 64;
inline constexpr int MAX_SPAWN_VARS_CHARS = 4096;

// like a protocol version, but for mods
#define GAME_VERSION "basejka-1"

#define DEFAULT_SABER "Kyle"
#define DEFAULT_SABER_STAFF "dual_1"
#define DEFAULT_SABER_MODEL "models/weapons2/saber/saber_w.glm"
#define DEFAULT_MODEL "kyle"
#define DEFAULT_MODEL_FEMALE "jan"

#define DEFAULT_REDTEAM_NAME "Empire"
#define DEFAULT_BLUETEAM_NAME "Rebellion"

inline constexpr int STEPSIZE = 18;

#define DEFAULT_FORCEPOWERS "5-1-000000000000000000"
inline constexpr int DEFAULT_FORCEPOWERS_LEN = 22; // numPowers + rank + side + separators
//"rank-side-heal.lev.speed.push.pull.tele.grip.lightning.rage.protect.absorb.teamheal.teamforce.drain.see"

inline constexpr int DEFAULT_GRAVITY = 800;
inline constexpr int GIB_HEALTH = -40;
inline constexpr double ARMOR_PROTECTION = 0.50;       // Shields only stop 50% of armor-piercing dmg
inline constexpr double ARMOR_REDUCTION_FACTOR = 0.50; // Certain damage doesn't take off armor as efficiently

inline constexpr int JUMP_VELOCITY = 225; // 270

inline constexpr int MAX_ITEMS = 256;

inline constexpr int RANK_TIED_FLAG = 0x4000;

inline constexpr int ITEM_RADIUS = 15; // item sizes are needed for client side pickup detection

inline constexpr int SCORE_NOT_PRESENT = -9999; // for the CS_SCORES[12] when only one player is present

inline constexpr int VOTE_TIME = 30000; // 30 seconds before vote times out

inline constexpr int DEFAULT_MINS_2 = -24;
inline constexpr int DEFAULT_MAXS_2 = 40;
inline constexpr int CROUCH_MAXS_2 = 16;
inline constexpr int STANDARD_VIEWHEIGHT_OFFSET = -4;

inline constexpr int MINS_Z = -24;
inline constexpr int DEFAULT_VIEWHEIGHT = DEFAULT_MAXS_2 + STANDARD_VIEWHEIGHT_OFFSET; // 26
inline constexpr int CROUCH_VIEWHEIGHT = CROUCH_MAXS_2 + STANDARD_VIEWHEIGHT_OFFSET;   // 12
inline constexpr int DEAD_VIEWHEIGHT = -16;

inline constexpr int MAX_CLIENT_SCORE_SEND = 20;

//
// config strings are a general means of communicating variable length strings
// from the server to all connected clients.
//

// CS_SERVERINFO and CS_SYSTEMINFO are defined in q_shared.h
inline constexpr int CS_MUSIC = 2;
inline constexpr int CS_MESSAGE = 3; // from the map worldspawn's message field
inline constexpr int CS_MOTD = 4;    // g_motd string for server message of the day
inline constexpr int CS_WARMUP = 5;  // server time when the match will be restarted
inline constexpr int CS_SCORES1 = 6;
inline constexpr int CS_SCORES2 = 7;
inline constexpr int CS_VOTE_TIME = 8;
inline constexpr int CS_VOTE_STRING = 9;
inline constexpr int CS_VOTE_YES = 10;
inline constexpr int CS_VOTE_NO = 11;

inline constexpr int CS_TEAMVOTE_TIME = 12;
inline constexpr int CS_TEAMVOTE_STRING = 14;
inline constexpr int CS_TEAMVOTE_YES = 16;
inline constexpr int CS_TEAMVOTE_NO = 18;

inline constexpr int CS_GAME_VERSION = 20;
inline constexpr int CS_LEVEL_START_TIME = 21; // so the timer only shows the current level
inline constexpr int CS_INTERMISSION = 22;     // when 1, fraglimit/timelimit has been hit and intermission will start in a second or two
inline constexpr int CS_FLAGSTATUS = 23;       // string indicating flag status in CTF
inline constexpr int CS_SHADERSTATE = 24;

inline constexpr int CS_ITEMS = 27; // string of 0's and 1's that tell which items are present

inline constexpr int CS_CLIENT_JEDIMASTER = 28;  // current jedi master
inline constexpr int CS_CLIENT_DUELWINNER = 29;  // current duel round winner - needed for printing at top of scoreboard
inline constexpr int CS_CLIENT_DUELISTS = 30;    // client numbers for both current duelists. Needed for a number of client-side things.
inline constexpr int CS_CLIENT_DUELHEALTHS = 31; // nmckenzie: DUEL_HEALTH.  Hopefully adding this cs is safe and good?
inline constexpr int CS_GLOBAL_AMBIENT_SET = 32;

inline constexpr int CS_LEGACY_FIXES = 36;

inline constexpr int CS_AMBIENT_SET = 37;

inline constexpr int CS_SIEGE_STATE = CS_AMBIENT_SET + MAX_AMBIENT_SETS;
inline constexpr int CS_SIEGE_OBJECTIVES = CS_SIEGE_STATE + 1;
inline constexpr int CS_SIEGE_TIMEOVERRIDE = CS_SIEGE_OBJECTIVES + 1;
inline constexpr int CS_SIEGE_WINTEAM = CS_SIEGE_TIMEOVERRIDE + 1;
inline constexpr int CS_SIEGE_ICONS = CS_SIEGE_WINTEAM + 1;

inline constexpr int CS_MODELS = CS_SIEGE_ICONS + 1;
inline constexpr int CS_SKYBOXORG = CS_MODELS + MAX_MODELS; // rww - skybox info
inline constexpr int CS_SOUNDS = CS_SKYBOXORG + 1;
inline constexpr int CS_ICONS = CS_SOUNDS + MAX_SOUNDS;
inline constexpr int CS_PLAYERS = CS_ICONS + MAX_ICONS;
/*
Ghoul2 Insert Start
*/
inline constexpr int CS_G2BONES = CS_PLAYERS + MAX_CLIENTS;
// rww - used to be CS_CHARSKINS, but I have eliminated the need for that.
/*
Ghoul2 Insert End
*/
inline constexpr int CS_LOCATIONS = CS_G2BONES + MAX_G2BONES;
inline constexpr int CS_PARTICLES = CS_LOCATIONS + MAX_LOCATIONS;
inline constexpr int CS_EFFECTS = CS_PARTICLES + MAX_LOCATIONS;
inline constexpr int CS_LIGHT_STYLES = CS_EFFECTS + MAX_FX;

// rwwRMG - added:
inline constexpr int CS_TERRAINS = CS_LIGHT_STYLES + (MAX_LIGHT_STYLES * 3);
inline constexpr int CS_BSP_MODELS = CS_TERRAINS + MAX_TERRAINS;

inline constexpr int CS_MAX = CS_BSP_MODELS + MAX_SUB_BSP;

static_assert(CS_MAX <= MAX_CONFIGSTRINGS, "overflow: (CS_MAX) > MAX_CONFIGSTRINGS");

enum class legacyFixes_t {
    LEGACYFIX_SABERMOVEDATA = 0,
    LEGACYFIX_WEAPONATTACKANIM,
    LEGACYFIX_RUNWALKANIMS,
    /*
    m    m                        ""#      "             m                    m
    #    #  mmm   m   m             #    mmm     mmm   mm#mm   mmm   m mm     #
    #mmmm# #"  #  "m m"             #      #    #   "    #    #"  #  #"  #    #
    #    # #""""   #m#              #      #     """m    #    #""""  #   #    "
    #    # "#mm"   "#      #        "mm  mm#mm  "mmm"    "mm  "#mm"  #   #    #
                   m"     "
                  ""
    Forks of OpenJK should NOT add to or modify the legacy fixes values
    Removal, replacement or adding of new flags might lead to incompatibilities
    Forks should define their own configstring or serverinfo cvar instead of modifying this
    */
};

enum class g2ModelParts_t {
    G2_MODELPART_HEAD = 10,
    G2_MODELPART_WAIST,
    G2_MODELPART_LARM,
    G2_MODELPART_RARM,
    G2_MODELPART_RHAND,
    G2_MODELPART_LLEG,
    G2_MODELPART_RLEG
};
template <> inline constexpr bool enableEnumArithmetic<g2ModelParts_t> = true;

inline constexpr int BG_NUM_TOGGLEABLE_SURFACES = 31;

inline constexpr int MAX_CUSTOM_SIEGE_SOUNDS = 30;

extern const char* bg_customSiegeSoundNames[MAX_CUSTOM_SIEGE_SOUNDS];

extern const char* bgToggleableSurfaces[BG_NUM_TOGGLEABLE_SURFACES];
extern const int bgToggleableSurfaceDebris[BG_NUM_TOGGLEABLE_SURFACES];

enum class forceHandAnims_t {
    HANDEXTEND_NONE = 0,
    HANDEXTEND_FORCEPUSH,
    HANDEXTEND_FORCEPULL,
    HANDEXTEND_FORCE_HOLD,
    HANDEXTEND_SABERPULL,
    HANDEXTEND_CHOKE, // use handextend priorities to choke someone being gripped
    HANDEXTEND_WEAPONREADY,
    HANDEXTEND_DODGE,
    HANDEXTEND_KNOCKDOWN,
    HANDEXTEND_DUELCHALLENGE,
    HANDEXTEND_TAUNT,

    HANDEXTEND_PRETHROW,
    HANDEXTEND_POSTTHROW,
    HANDEXTEND_PRETHROWN,
    HANDEXTEND_POSTTHROWN,

    HANDEXTEND_DRAGGING,

    HANDEXTEND_JEDITAUNT,
};

enum class brokenLimb_t { BROKENLIMB_NONE = 0, BROKENLIMB_LARM, BROKENLIMB_RARM, NUM_BROKENLIMBS };

// for supplier class items
inline constexpr int TOSS_DEBOUNCE_TIME = 5000;

enum class gametype_t {
    GT_UNKNOWN = -1, // a name that matches no game type
    GT_FFA,          // free for all
    GT_HOLOCRON,     // holocron ffa
    GT_JEDIMASTER,   // jedi master
    GT_DUEL,         // one on one tournament
    GT_POWERDUEL,
    GT_SINGLE_PLAYER, // single player ffa

    //-- team games go after this --

    GT_TEAM,  // team deathmatch
    GT_SIEGE, // siege
    GT_CTF,   // capture the flag
    GT_CTY,
    GT_MAX_GAME_TYPE
};

// masks of game types, one bit per game type
inline constexpr int GTB_NOTTEAM = Bit(gametype_t::GT_FFA) | Bit(gametype_t::GT_HOLOCRON) | Bit(gametype_t::GT_JEDIMASTER) | Bit(gametype_t::GT_DUEL) |
                                   Bit(gametype_t::GT_POWERDUEL) | Bit(gametype_t::GT_SINGLE_PLAYER); // the game types that are not team-based
inline constexpr int GTB_ALL =
    GTB_NOTTEAM | Bit(gametype_t::GT_TEAM) | Bit(gametype_t::GT_SIEGE) | Bit(gametype_t::GT_CTF) | Bit(gametype_t::GT_CTY); // every game type

enum class flagStatus_t {
    FLAG_UNSET = -1, // before the first update, never sent: forces it
    FLAG_ATBASE = 0,
    FLAG_TAKEN,      // CTF
    FLAG_TAKEN_RED,  // One Flag CTF
    FLAG_TAKEN_BLUE, // One Flag CTF
    FLAG_DROPPED
};

enum class gender_t { GENDER_MALE, GENDER_FEMALE, GENDER_NEUTER };

extern EnumArray<vec3_t, weapon_t, weapon_t::WP_NUM_WEAPONS> WP_MuzzlePoint;

extern forcePowers_t forcePowerSorted[std::to_underlying(forcePowers_t::NUM_FORCE_POWERS)];

enum class saberLockType_t { SABERLOCK_TOP, SABERLOCK_SIDE, SABERLOCK_LOCK, SABERLOCK_BREAK, SABERLOCK_SUPERBREAK, SABERLOCK_WIN, SABERLOCK_LOSE };

enum class direction_t { DIR_RIGHT, DIR_LEFT, DIR_FRONT, DIR_BACK };

/*
===================================================================================

PMOVE MODULE

The pmove code takes a playerState_t and a usercmd_t and generates a new playerState_t
and some other output data.  Used for local prediction on the client game and true
movement on the server game.
===================================================================================
*/

#pragma pack(push, 1)
typedef struct animation_s {
    unsigned short firstFrame;
    unsigned short numFrames;
    short frameLerp; // msec between frames
    // initialLerp is abs(frameLerp)
    signed char loopFrames; // 0 to numFrames
} animation_t;
#pragma pack(pop)

// the animations of an animation file, indexed by animation
using animSet_t = EnumArray<animation_t, animNumber_t, animNumber_t::MAX_TOTALANIMATIONS>;

extern bool BGPAFtextLoaded;
extern animSet_t bgHumanoidAnimations;

inline constexpr int MAX_ANIM_FILES = 16;
inline constexpr int MAX_ANIM_EVENTS = 300;

enum class footstepType_t { FOOTSTEP_R, FOOTSTEP_L, FOOTSTEP_HEAVY_R, FOOTSTEP_HEAVY_L, NUM_FOOTSTEP_TYPES };

extern stringID_table_t animEventTypeTable[MAX_ANIM_EVENTS + 1];
extern stringID_table_t footstepTypeTable[std::to_underlying(footstepType_t::NUM_FOOTSTEP_TYPES) + 1];
extern stringID_table_t animTable[std::to_underlying(animNumber_t::MAX_ANIMATIONS) + 1];

// the animation a file or a script names, none for a name the table does not have
[[nodiscard]] inline std::optional<animNumber_t> BG_AnimFromName(const char* name)
{
    const int anim = GetIDForString(animTable, name);
    if (anim == -1) {
        return std::nullopt;
    }
    return static_cast<animNumber_t>(anim);
}

// the name of an animation: the name table lists every animation in its order
[[nodiscard]] inline const char* BG_AnimName(animNumber_t anim)
{
    return animTable[std::to_underlying(anim)].name;
}

// size of Anim eventData array...
inline constexpr int MAX_RANDOM_ANIM_SOUNDS = 4;
inline constexpr int AED_ARRAY_SIZE = MAX_RANDOM_ANIM_SOUNDS + 3;
// indices for AEV_SOUND data
inline constexpr int AED_SOUNDINDEX_START = 0;
inline constexpr int AED_SOUNDINDEX_END = MAX_RANDOM_ANIM_SOUNDS - 1;
inline constexpr int AED_SOUND_NUMRANDOMSNDS = MAX_RANDOM_ANIM_SOUNDS;
inline constexpr int AED_SOUND_PROBABILITY = MAX_RANDOM_ANIM_SOUNDS + 1;
// indices for AEV_SOUNDCHAN data
inline constexpr int AED_SOUNDCHANNEL = MAX_RANDOM_ANIM_SOUNDS + 2;
// indices for AEV_FOOTSTEP data
inline constexpr int AED_FOOTSTEP_TYPE = 0;
inline constexpr int AED_FOOTSTEP_PROBABILITY = 1;
// indices for AEV_EFFECT data
inline constexpr int AED_EFFECTINDEX = 0;
inline constexpr int AED_BOLTINDEX = 1;
inline constexpr int AED_EFFECT_PROBABILITY = 2;
inline constexpr int AED_MODELINDEX = 3;
// indices for AEV_FIRE data
inline constexpr int AED_FIRE_ALT = 0;
inline constexpr int AED_FIRE_PROBABILITY = 1;
// indices for AEV_MOVE data
inline constexpr int AED_MOVE_FWD = 0;
inline constexpr int AED_MOVE_RT = 1;
inline constexpr int AED_MOVE_UP = 2;
// indices for AEV_SABER_SWING data
inline constexpr int AED_SABER_SWING_SABERNUM = 0;
inline constexpr int AED_SABER_SWING_TYPE = 1;
inline constexpr int AED_SABER_SWING_PROBABILITY = 2;
// indices for AEV_SABER_SPIN data
inline constexpr int AED_SABER_SPIN_SABERNUM = 0;
inline constexpr int AED_SABER_SPIN_TYPE = 1; // 0 = saberspinoff, 1 = saberspin, 2-4 = saberspin1-saberspin3
inline constexpr int AED_SABER_SPIN_PROBABILITY = 2;

enum class animEventType_t { // NOTENOTE:  Be sure to update animEventTypeTable and ParseAnimationEvtBlock(...) if you change this enum list!
    AEV_NONE,
    AEV_SOUND,       // # animID AEV_SOUND framenum soundpath randomlow randomhi chancetoplay
    AEV_FOOTSTEP,    // # animID AEV_FOOTSTEP framenum footstepType chancetoplay
    AEV_EFFECT,      // # animID AEV_EFFECT framenum effectpath boltName chancetoplay
    AEV_FIRE,        // # animID AEV_FIRE framenum altfire chancetofire
    AEV_MOVE,        // # animID AEV_MOVE framenum forwardpush rightpush uppush
    AEV_SOUNDCHAN,   // # animID AEV_SOUNDCHAN framenum CHANNEL soundpath randomlow randomhi chancetoplay
    AEV_SABER_SWING, // # animID AEV_SABER_SWING framenum CHANNEL randomlow randomhi chancetoplay
    AEV_SABER_SPIN,  // # animID AEV_SABER_SPIN framenum CHANNEL chancetoplay
    AEV_NUM_AEV
};

typedef struct animevent_s {
    animEventType_t eventType;
    unsigned short keyFrame;                // Frame to play event on
    signed short eventData[AED_ARRAY_SIZE]; // Unique IDs, can be soundIndex of sound file to play OR effect index or footstep type, etc.
    char* stringData; // we allow storage of one string, temporarily (in case we have to look up an index later, then make sure to set stringData to nullptr so
                      // we only do the look-up once)
} animevent_t;

typedef struct bgLoadedAnim_s {
    char filename[MAX_QPATH];
    animSet_t* anims;
    //	animsounds_t	torsoAnimSnds[MAX_ANIM_SOUNDS];
    //	animsounds_t	legsAnimSnds[MAX_ANIM_SOUNDS];
    //	bool		soundsCached;
} bgLoadedAnim_t;

typedef struct bgLoadedEvents_s {
    char filename[MAX_QPATH];
    animevent_t torsoAnimEvents[MAX_ANIM_EVENTS];
    animevent_t legsAnimEvents[MAX_ANIM_EVENTS];
    bool eventsParsed;
} bgLoadedEvents_t;

extern bgLoadedAnim_t bgAllAnims[MAX_ANIM_FILES];

// In SP this is shared in with the anim stuff, and humanoid anim sets can be loaded
// multiple times just for the sake of sounds being different. We probably wouldn't
// care normally but since we're working in VMs we have to do everything possible to
// cut memory cost.
// On the bright side this also means we're cutting a rather large size out of
// required game-side memory.
#ifndef _GAME
extern bgLoadedEvents_t bgAllEvents[MAX_ANIM_FILES];
extern int bgNumAnimEvents;
#endif

enum class pmtype_t {
    PM_NORMAL,        // can accelerate and turn
    PM_JETPACK,       // special jetpack movement
    PM_FLOAT,         // float with no gravity in general direction of velocity (intended for gripping)
    PM_NOCLIP,        // noclip movement
    PM_SPECTATOR,     // still run into walls
    PM_DEAD,          // no acceleration or turning, but free falling
    PM_FREEZE,        // stuck in place with no control
    PM_INTERMISSION,  // no movement or status bar
    PM_SPINTERMISSION // no movement or status bar
};

enum class weaponstate_t {
    WEAPON_READY,
    WEAPON_RAISING,
    WEAPON_DROPPING,
    WEAPON_FIRING,
    WEAPON_CHARGING,
    WEAPON_CHARGING_ALT,
    WEAPON_IDLE, // lowered		// NOTENOTE Added with saber
};

enum class forceMasteries_t {
    FORCE_MASTERY_UNINITIATED,
    FORCE_MASTERY_INITIATE,
    FORCE_MASTERY_PADAWAN,
    FORCE_MASTERY_JEDI,
    FORCE_MASTERY_JEDI_GUARDIAN,
    FORCE_MASTERY_JEDI_ADEPT,
    FORCE_MASTERY_JEDI_KNIGHT,
    FORCE_MASTERY_JEDI_MASTER,
    NUM_FORCE_MASTERY_LEVELS
};
template <> inline constexpr bool enableEnumArithmetic<forceMasteries_t> = true;

extern const EnumArray<const char*, forceMasteries_t, forceMasteries_t::NUM_FORCE_MASTERY_LEVELS> forceMasteryLevels;
extern const EnumArray<int, forceMasteries_t, forceMasteries_t::NUM_FORCE_MASTERY_LEVELS> forceMasteryPoints;

extern EnumArray<EnumArray<int, forcePowerLevels_t, forcePowerLevels_t::NUM_FORCE_POWER_LEVELS>, forcePowers_t, forcePowers_t::NUM_FORCE_POWERS>
    bgForcePowerCost;

// pmove->pm_flags
enum class pmoveFlags_t {
    PMF_NONE = 0,
    PMF_DUCKED = 1,
    PMF_JUMP_HELD = 2,
    PMF_ROLLING = 4,
    PMF_BACKWARDS_JUMP = 8,   // go into backwards land
    PMF_BACKWARDS_RUN = 16,   // coast down to backwards run
    PMF_TIME_LAND = 32,       // pm_time is time before rejump
    PMF_TIME_KNOCKBACK = 64,  // pm_time is an air-accelerate only time
    PMF_FIX_MINS = 128,       // mins have been brought up, keep tracing down to fix them
    PMF_TIME_WATERJUMP = 256, // pm_time is waterjump
    PMF_RESPAWNED = 512,      // clear after attack and jump buttons come up
    PMF_USE_ITEM_HELD = 1024,
    PMF_UPDATE_ANIM = 2048,    // The server updated the animation, the pmove should set the ghoul2 anim to match.
    PMF_FOLLOW = 4096,         // spectate following another player
    PMF_SCOREBOARD = 8192,     // spectate as a scoreboard
    PMF_STUCK_TO_WALL = 16384, // grabbing a wall

    PMF_ALL_TIMES = (PMF_TIME_WATERJUMP | PMF_TIME_LAND | PMF_TIME_KNOCKBACK),
};
template <> inline constexpr bool enableEnumFlags<pmoveFlags_t> = true;

inline constexpr int MAXTOUCH = 32;

typedef struct bgEntity_s {
    entityState_t s;
    playerState_t* playerState;
    Vehicle_t* m_pVehicle; // vehicle data
    void* ghoul2;          // g2 instance
    int localAnimIndex;    // index locally (game/cgame) to anim data for this skel
    vec3_t modelScale;     // needed for g2 collision

    // Data type(s) must directly correspond to the head of the gentity and centity structures
#if defined(__GNUC__) || defined(__GCC__) || defined(MINGW32) || defined(MACOS_X)
} _bgEntity_t;
#else
} bgEntity_t;
#endif

typedef struct pmove_s {
    // state (in / out)
    playerState_t* ps;

    // rww - shared ghoul2 stuff (not actually the same data, but hey)
    void* ghoul2;
    int g2Bolts_LFoot;
    int g2Bolts_RFoot;
    vec3_t modelScale;

    // hacky bool so we know if we're dealing with a nonhumanoid (which is probably a rockettrooper)
    bool nonHumanoid;

    // command (in)
    usercmd_t cmd;
    contentsFlags_t tracemask; // collide against these types of surfaces
    int debugLevel;            // if set, diagnostic output will be printed
    bool noFootsteps;          // if the game is setup for no footsteps by the server
    bool gauntletHit;          // true if a gauntlet attack would actually hit something

    int framecount;

    // results (out)
    int numtouch;
    int touchents[MAXTOUCH];

    entity_event_t useEvent;

    vec3_t mins, maxs; // bounding box size

    contentsFlags_t watertype;
    int waterlevel;

    gametype_t gametype;

    int debugMelee;
    int stepSlideFix;
    int noSpecMove;

    animSet_t* animations;

    float xyspeed;

    // callbacks to test the world
    // these will be different functions during game and cgame
    void (*trace)(trace_t* results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, contentsFlags_t contentMask);
    contentsFlags_t (*pointcontents)(const vec3_t point, int passEntityNum);

    int checkDuelLoss;

    // rww - bg entitystate access method
    bgEntity_t* baseEnt; // base address of the entity array (g_entities or cg_entities)
    int entSize;         // size of the struct (gentity_t or centity_t) so things can be dynamic
} pmove_t;

extern pmove_t* pm;

#include <shared/qcommon/q_animflags.h>

// if a full pmove isn't done on the client, you can just update the angles
void PM_UpdateViewAngles(playerState_t* ps, const usercmd_t* cmd);
void Pmove(pmove_t* pmove);

//===================================================================================

// playerState_t->stats[] indexes
// NOTE: may not have more than 16
enum class statIndex_t {
    STAT_HEALTH,
    STAT_HOLDABLE_ITEM,
    STAT_HOLDABLE_ITEMS,
    STAT_PERSISTANT_POWERUP,
    // MAKE SURE STAT_WEAPONS REMAINS 4!!!!
    // There is a hardcoded reference in msg.cpp to send it in 32 bits -rww
    STAT_WEAPONS = 4, // 16 bit fields
    STAT_ARMOR,
    STAT_DEAD_YAW,      // look this direction when dead (FIXME: get rid of?)
    STAT_CLIENTS_READY, // bit mask of clients wishing to exit the intermission (FIXME: configstring?)
    STAT_MAX_HEALTH     // health / armor limit, changable by handicap
};

// playerState_t->persistant[] indexes
// these fields are the only part of playerState_t that isn't
// cleared on respawn
// NOTE: may not have more than 16
enum class persEnum_t {
    PERS_SCORE,          // !!! MUST NOT CHANGE, SERVER AND GAME BOTH REFERENCE !!!
    PERS_HITS,           // total points damage inflicted so damage beeps can sound on change
    PERS_RANK,           // player rank or team rank
    PERS_TEAM,           // player team
    PERS_SPAWN_COUNT,    // incremented every respawn
    PERS_PLAYEREVENTS,   // 16 bits that can be flipped for events
    PERS_ATTACKER,       // clientnum of last damage inflicter
    PERS_ATTACKEE_ARMOR, // health/armor of last person we attacked
    PERS_KILLED,         // count of the number of times you died
    // player awards tracking
    PERS_IMPRESSIVE_COUNT,    // two railgun hits in a row
    PERS_EXCELLENT_COUNT,     // two successive kills in a short amount of time
    PERS_DEFEND_COUNT,        // defend awards
    PERS_ASSIST_COUNT,        // assist awards
    PERS_GAUNTLET_FRAG_COUNT, // kills with the gauntlet
    PERS_CAPTURES             // captures
};

// entityState_t->eFlags
enum class entityFlags_t : uint32_t {
    EF_NONE = 0,
    EF_G2ANIMATING = (1 << 0), // perform g2 bone anims based on torsoAnim and legsAnim, works for ET_GENERAL -rww
    EF_DEAD = (1 << 1),        // don't draw a foe marker over players with EF_DEAD
    // EF_BOUNCE_SHRAPNEL		= (1<<2),		// special shrapnel flag
    // do not use eflags for server-only things, it wastes bandwidth -rww
    EF_RADAROBJECT = (1 << 2), // display on team radar

    EF_TELEPORT_BIT = (1 << 3), // toggled every time the origin abruptly changes

    EF_SHADER_ANIM = (1 << 4), // Animating shader (by s.frame)

    EF_PLAYER_EVENT = (1 << 5),
    // EF_BOUNCE				= (1<<5),		// for missiles
    // EF_BOUNCE_HALF			= (1<<6),		// for missiles
    // these aren't even referenced in bg or client code and do not need to be eFlags, so I
    // am using these flags for rag stuff -rww

    EF_RAG = (1 << 6), // ragdoll him even if he's alive

    EF_PERMANENT = (1 << 7), // rww - I am claiming this. (for permanent entities)

    EF_NODRAW = (1 << 8),          // may have an event, but no model (unspawned items)
    EF_FIRING = (1 << 9),          // for lightning gun
    EF_ALT_FIRING = (1 << 10),     // for alt-fires, mostly for lightning guns though
    EF_JETPACK_ACTIVE = (1 << 11), // jetpack is activated

    EF_NOT_USED_1 = (1 << 12), // not used

    EF_TALK = (1 << 13),       // draw a talk balloon
    EF_CONNECTION = (1 << 14), // draw a connection trouble sprite
    EF_NOT_USED_6 = (1 << 15), // not used

    EF_NOT_USED_2 = (1 << 16), // not used
    EF_NOT_USED_3 = (1 << 17), // not used
    EF_NOT_USED_4 = (1 << 18), // not used

    EF_BODYPUSH = (1 << 19), // rww - claiming this for fullbody push effect

    EF_DOUBLE_AMMO = (1 << 20),     // Hacky way to get around ammo max
    EF_SEEKERDRONE = (1 << 21),     // show seeker drone floating around head
    EF_MISSILE_STICK = (1 << 22),   // missiles that stick to the wall.
    EF_ITEMPLACEHOLDER = (1 << 23), // item effect
    EF_SOUNDTRACKER = (1 << 24),    // sound position needs to be updated in relation to another entity
    EF_DROPPEDWEAPON = (1 << 25),   // it's a dropped weapon
    EF_DISINTEGRATION = (1 << 26),  // being disintegrated by the disruptor
    EF_INVULNERABLE = (1 << 27),    // just spawned in or whatever, so is protected

    EF_CLIENTSMOOTH = (1 << 28), // standard lerporigin smooth override on client

    EF_JETPACK = (1 << 29),         // rww - wearing a jetpack
    EF_JETPACK_FLAMING = (1 << 30), // rww - jetpack fire effect

    EF_NOT_USED_5 = (1u << 31), // not used
};
template <> inline constexpr bool enableEnumFlags<entityFlags_t> = true;

// These new EF2_??? flags were added for NPCs, they really should not be used often.
// NOTE: we only allow 10 of these!
enum class entityFlags2_t {
    EF2_NONE = 0,
    EF2_HELD_BY_MONSTER = (1 << 0),  // Being held by something, like a Rancor or a Wampa
    EF2_USE_ALT_ANIM = (1 << 1),     // For certain special runs/stands for creatures like the Rancor and Wampa whose runs/stands are conditional
    EF2_ALERTED = (1 << 2),          // For certain special anims, for Rancor: means you've had an enemy, so use the more alert stand
    EF2_GENERIC_NPC_FLAG = (1 << 3), // So far, used for Rancor...
    EF2_FLYING = (1 << 4),           // Flying FIXME: only used on NPCs doesn't *really* have to be passed over, does it?
    EF2_HYPERSPACE = (1 << 5), // Used to both start the hyperspace effect on the predicted client and to let the vehicle know it can now jump into hyperspace
                               // (after turning to face the proper angle)
    EF2_BRACKET_ENTITY = (1 << 6), // Draw as bracketed
    EF2_SHIP_DEATH = (1 << 7),     // "died in ship" mode
    EF2_NOT_USED_1 = (1 << 8),     // not used
};
template <> inline constexpr bool enableEnumFlags<entityFlags2_t> = true;

enum class effectTypes_t {
    EFFECT_NONE = 0,
    EFFECT_SMOKE,
    EFFECT_EXPLOSION,
    EFFECT_EXPLOSION_PAS,
    EFFECT_SPARK_EXPLOSION,
    EFFECT_EXPLOSION_TRIPMINE,
    EFFECT_EXPLOSION_DETPACK,
    EFFECT_EXPLOSION_FLECHETTE,
    EFFECT_STUNHIT,
    EFFECT_EXPLOSION_DEMP2ALT,
    EFFECT_EXPLOSION_TURRET,
    EFFECT_SPARKS,
    EFFECT_WATER_SPLASH,
    EFFECT_ACID_SPLASH,
    EFFECT_LAVA_SPLASH,
    EFFECT_LANDING_MUD,
    EFFECT_LANDING_SAND,
    EFFECT_LANDING_DIRT,
    EFFECT_LANDING_SNOW,
    EFFECT_LANDING_GRAVEL,
    EFFECT_MAX
};

// NOTE: may not have more than 16
enum class powerup_t {
    PW_NONE,

    PW_QUAD,
    PW_BATTLESUIT,

    PW_PULL,

    PW_REDFLAG,
    PW_BLUEFLAG,
    PW_NEUTRALFLAG,

    PW_SHIELDHIT,

    PW_SPEEDBURST,
    PW_DISINT_4,
    PW_SPEED,
    PW_CLOAKED,
    PW_FORCE_ENLIGHTENED_LIGHT,
    PW_FORCE_ENLIGHTENED_DARK,
    PW_FORCE_BOON,
    PW_YSALAMIRI,

    PW_NUM_POWERUPS

};
template <> inline constexpr bool enableEnumArithmetic<powerup_t> = true;

enum class holdable_t {
    HI_NONE,

    HI_SEEKER,
    HI_SHIELD,
    HI_MEDPAC,
    HI_MEDPAC_BIG,
    HI_BINOCULARS,
    HI_SENTRY_GUN,
    HI_JETPACK,

    HI_HEALTHDISP,
    HI_AMMODISP,
    HI_EWEB,
    HI_CLOAK,

    HI_NUM_HOLDABLE
};
template <> inline constexpr bool enableEnumArithmetic<holdable_t> = true;

enum class ctfMsg_t {
    CTFMESSAGE_FRAGGED_FLAG_CARRIER,
    CTFMESSAGE_FLAG_RETURNED,
    CTFMESSAGE_PLAYER_RETURNED_FLAG,
    CTFMESSAGE_PLAYER_CAPTURED_FLAG,
    CTFMESSAGE_PLAYER_GOT_FLAG
};

// reward sounds (stored in ps->persistant[PERS_PLAYEREVENTS])
enum class playerEventFlags_t {
    PLAYEREVENT_NONE = 0,
    PLAYEREVENT_DENIEDREWARD = 0x0001,
    PLAYEREVENT_GAUNTLETREWARD = 0x0002,
    // OJKFIXME: add holy shit :D
    PLAYEREVENT_HOLYSHIT = 0x0004,
};
template <> inline constexpr bool enableEnumFlags<playerEventFlags_t> = true;

// entityState_t->event values
// entity events are for effects that take place reletive
// to an existing entities origin.  Very network efficient.

// two bits at the top of the entityState->event field
// will be incremented with each change in the event so
// that an identical event started twice in a row can
// be distinguished.  And off the value with ~EV_EVENT_BITS
// to retrieve the actual event number
inline constexpr int EV_EVENT_BIT1 = 0x00000100;
inline constexpr int EV_EVENT_BIT2 = 0x00000200;
inline constexpr int EV_EVENT_BITS = EV_EVENT_BIT1 | EV_EVENT_BIT2;

inline constexpr int EVENT_VALID_MSEC = 300;

enum class pdSounds_t { PDSOUND_NONE, PDSOUND_PROTECTHIT, PDSOUND_PROTECT, PDSOUND_ABSORBHIT, PDSOUND_ABSORB, PDSOUND_FORCEJUMP, PDSOUND_FORCEGRIP };

enum class entity_event_t {
    EV_NONE,

    EV_CLIENTJOIN,

    EV_FOOTSTEP,
    EV_FOOTSTEP_METAL,
    EV_FOOTSPLASH,
    EV_FOOTWADE,
    EV_SWIM,

    EV_STEP_4,
    EV_STEP_8,
    EV_STEP_12,
    EV_STEP_16,

    EV_FALL,

    EV_JUMP_PAD, // boing sound at origin, jump sound on player

    EV_GHOUL2_MARK, // create a projectile impact mark on something with a client-side g2 instance.

    EV_GLOBAL_DUEL,
    EV_PRIVATE_DUEL,

    EV_JUMP,
    EV_ROLL,
    EV_WATER_TOUCH, // foot touches
    EV_WATER_LEAVE, // foot leaves
    EV_WATER_UNDER, // head touches
    EV_WATER_CLEAR, // head leaves

    EV_ITEM_PICKUP,        // normal item pickups are predictable
    EV_GLOBAL_ITEM_PICKUP, // powerup / team sounds are broadcast to everyone

    EV_VEH_FIRE,

    EV_NOAMMO,
    EV_CHANGE_WEAPON,
    EV_FIRE_WEAPON,
    EV_ALT_FIRE,
    EV_SABER_ATTACK,
    EV_SABER_HIT,
    EV_SABER_BLOCK,
    EV_SABER_CLASHFLARE,
    EV_SABER_UNHOLSTER,
    EV_BECOME_JEDIMASTER,
    EV_DISRUPTOR_MAIN_SHOT,
    EV_DISRUPTOR_SNIPER_SHOT,
    EV_DISRUPTOR_SNIPER_MISS,
    EV_DISRUPTOR_HIT,
    EV_DISRUPTOR_ZOOMSOUND,

    EV_PREDEFSOUND,

    EV_TEAM_POWER,

    EV_SCREENSHAKE,

    EV_LOCALTIMER,

    EV_USE, // +Use key

    EV_USE_ITEM0,
    EV_USE_ITEM1,
    EV_USE_ITEM2,
    EV_USE_ITEM3,
    EV_USE_ITEM4,
    EV_USE_ITEM5,
    EV_USE_ITEM6,
    EV_USE_ITEM7,
    EV_USE_ITEM8,
    EV_USE_ITEM9,
    EV_USE_ITEM10,
    EV_USE_ITEM11,
    EV_USE_ITEM12,
    EV_USE_ITEM13,
    EV_USE_ITEM14,
    EV_USE_ITEM15,

    EV_ITEMUSEFAIL,

    EV_ITEM_RESPAWN,
    EV_ITEM_POP,
    EV_PLAYER_TELEPORT_IN,
    EV_PLAYER_TELEPORT_OUT,

    EV_GRENADE_BOUNCE, // eventParm will be the soundindex
    EV_MISSILE_STICK,  // eventParm will be the soundindex

    EV_PLAY_EFFECT,
    EV_PLAY_EFFECT_ID,
    EV_PLAY_PORTAL_EFFECT_ID,

    EV_PLAYDOORSOUND,
    EV_PLAYDOORLOOPSOUND,
    EV_BMODEL_SOUND,

    EV_MUTE_SOUND,
    EV_VOICECMD_SOUND,
    EV_GENERAL_SOUND,
    EV_GLOBAL_SOUND, // no attenuation
    EV_GLOBAL_TEAM_SOUND,
    EV_ENTITY_SOUND,

    EV_PLAY_ROFF,

    EV_GLASS_SHATTER,
    EV_DEBRIS,
    EV_MISC_MODEL_EXP,

    EV_CONC_ALT_IMPACT,

    EV_MISSILE_HIT,
    EV_MISSILE_MISS,
    EV_MISSILE_MISS_METAL,
    EV_BULLET, // otherEntity is the shooter

    EV_PAIN,
    EV_DEATH1,
    EV_DEATH2,
    EV_DEATH3,
    EV_OBITUARY,

    EV_POWERUP_QUAD,
    EV_POWERUP_BATTLESUIT,

    EV_FORCE_DRAINED,

    EV_GIB_PLAYER, // gib a previously living player
    EV_SCOREPLUM,  // score plum

    EV_CTFMESSAGE,

    EV_BODYFADE,

    EV_SIEGE_ROUNDOVER,
    EV_SIEGE_OBJECTIVECOMPLETE,

    EV_DESTROY_GHOUL2_INSTANCE,

    EV_DESTROY_WEAPON_MODEL,

    EV_GIVE_NEW_RANK,
    EV_SET_FREE_SABER,
    EV_SET_FORCE_DISABLE,

    EV_WEAPON_CHARGE,
    EV_WEAPON_CHARGE_ALT,

    EV_SHIELD_HIT,

    EV_DEBUG_LINE,
    EV_TESTLINE,
    EV_STOPLOOPINGSOUND,
    EV_STARTLOOPINGSOUND,
    EV_TAUNT,

    // rww - Begin NPC sound events
    EV_ANGER1, // Say when acquire an enemy when didn't have one before
    EV_ANGER2,
    EV_ANGER3,

    EV_VICTORY1, // Say when killed an enemy
    EV_VICTORY2,
    EV_VICTORY3,

    EV_CONFUSE1, // Say when confused
    EV_CONFUSE2,
    EV_CONFUSE3,

    EV_PUSHED1, // Say when pushed
    EV_PUSHED2,
    EV_PUSHED3,

    EV_CHOKE1, // Say when choking
    EV_CHOKE2,
    EV_CHOKE3,

    EV_FFWARN, // ffire founds
    EV_FFTURN,
    // extra sounds for ST
    EV_CHASE1,
    EV_CHASE2,
    EV_CHASE3,
    EV_COVER1,
    EV_COVER2,
    EV_COVER3,
    EV_COVER4,
    EV_COVER5,
    EV_DETECTED1,
    EV_DETECTED2,
    EV_DETECTED3,
    EV_DETECTED4,
    EV_DETECTED5,
    EV_LOST1,
    EV_OUTFLANK1,
    EV_OUTFLANK2,
    EV_ESCAPING1,
    EV_ESCAPING2,
    EV_ESCAPING3,
    EV_GIVEUP1,
    EV_GIVEUP2,
    EV_GIVEUP3,
    EV_GIVEUP4,
    EV_LOOK1,
    EV_LOOK2,
    EV_SIGHT1,
    EV_SIGHT2,
    EV_SIGHT3,
    EV_SOUND1,
    EV_SOUND2,
    EV_SOUND3,
    EV_SUSPICIOUS1,
    EV_SUSPICIOUS2,
    EV_SUSPICIOUS3,
    EV_SUSPICIOUS4,
    EV_SUSPICIOUS5,
    // extra sounds for Jedi
    EV_COMBAT1,
    EV_COMBAT2,
    EV_COMBAT3,
    EV_JDETECTED1,
    EV_JDETECTED2,
    EV_JDETECTED3,
    EV_TAUNT1,
    EV_TAUNT2,
    EV_TAUNT3,
    EV_JCHASE1,
    EV_JCHASE2,
    EV_JCHASE3,
    EV_JLOST1,
    EV_JLOST2,
    EV_JLOST3,
    EV_DEFLECT1,
    EV_DEFLECT2,
    EV_DEFLECT3,
    EV_GLOAT1,
    EV_GLOAT2,
    EV_GLOAT3,
    EV_PUSHFAIL,

    EV_SIEGESPEC,

    EV_NUM_ENTITY_EVENTS
}; // There is a maximum of 256 events (8 bits transmission, 2 high bits for uniqueness)
template <> inline constexpr bool enableEnumArithmetic<entity_event_t> = true;

// The fields that carry an event with the two sequence bits above (an entity state's event, a player state's
// externalEvent, an event entity's eType past ET_EVENTS) are integers: an event goes in and comes out through these
[[nodiscard]] inline int BG_PackEvent(entity_event_t event, int sequenceBits = 0)
{
    return std::to_underlying(event) | sequenceBits;
}
[[nodiscard]] inline entity_event_t BG_UnpackEvent(int packed)
{
    return static_cast<entity_event_t>(packed & ~EV_EVENT_BITS);
}

// The event of a holdable item's use is EV_USE_ITEM0 plus the item
[[nodiscard]] inline entity_event_t BG_UseItemEvent(holdable_t item)
{
    return entity_event_t::EV_USE_ITEM0 + std::to_underlying(item);
}
[[nodiscard]] inline holdable_t BG_UsedItem(entity_event_t event)
{
    return static_cast<holdable_t>(event - entity_event_t::EV_USE_ITEM0);
}

enum class global_team_sound_t {
    GTS_RED_CAPTURE,
    GTS_BLUE_CAPTURE,
    GTS_RED_RETURN,
    GTS_BLUE_RETURN,
    GTS_RED_TAKEN,
    GTS_BLUE_TAKEN,
    GTS_REDTEAM_SCORED,
    GTS_BLUETEAM_SCORED,
    GTS_REDTEAM_TOOK_LEAD,
    GTS_BLUETEAM_TOOK_LEAD,
    GTS_TEAMS_ARE_TIED
};

enum class team_t {
    TEAM_FREE,
    TEAM_RED,
    TEAM_BLUE,
    TEAM_SPECTATOR,

    TEAM_NUM_TEAMS
};
template <> inline constexpr bool enableEnumArithmetic<team_t> = true;

// The player's team is kept in a cell of the networked persistant array, whose cells are integers
[[nodiscard]] inline team_t PS_Team(const playerState_t& ps)
{
    return static_cast<team_t>(ps.persistant[persEnum_t::PERS_TEAM]);
}
inline void PS_SetTeam(playerState_t& ps, team_t team)
{
    ps.persistant[persEnum_t::PERS_TEAM] = std::to_underlying(team);
}

// The reward sounds' bits, flipped in a cell of the networked persistant array so that the client sees each change
[[nodiscard]] inline playerEventFlags_t PS_PlayerEvents(const playerState_t& ps)
{
    return static_cast<playerEventFlags_t>(ps.persistant[persEnum_t::PERS_PLAYEREVENTS]);
}
inline void PS_TogglePlayerEvent(playerState_t& ps, playerEventFlags_t event)
{
    ps.persistant[persEnum_t::PERS_PLAYEREVENTS] ^= std::to_underlying(event);
}

// A user command's weapon, a byte of the client packet: the one conversion of the field
[[nodiscard]] inline weapon_t UC_Weapon(const usercmd_t& cmd)
{
    return static_cast<weapon_t>(cmd.weapon);
}
inline void UC_SetWeapon(usercmd_t& cmd, weapon_t weapon)
{
    cmd.weapon = std::to_underlying(weapon);
}

// Some events carry a number in the entity state's weapon field, a networked weapon_t (a saber's index, a client
// number, a flag): the one conversion of the field
[[nodiscard]] inline int ES_WeaponParm(const entityState_t& es)
{
    return std::to_underlying(es.weapon);
}
inline void ES_SetWeaponParm(entityState_t& es, int parm)
{
    es.weapon = static_cast<weapon_t>(parm);
}

// EV_NOAMMO's parameter for a weapon out of ammo that the player keeps: past the weapons, so that the client
// tells it from a weapon taken away
[[nodiscard]] inline int BG_NoAmmoEventParm(weapon_t weapon)
{
    return std::to_underlying(weapon_t::WP_NUM_WEAPONS) + std::to_underlying(weapon);
}

// An entity state's teamowner, a networked integer: the team of a player's item, a turret or a vehicle, the NPC team of an NPC
[[nodiscard]] inline team_t ES_Team(const entityState_t& es)
{
    return static_cast<team_t>(es.teamowner);
}
inline void ES_SetTeam(entityState_t& es, team_t team)
{
    es.teamowner = std::to_underlying(team);
}
[[nodiscard]] inline npcteam_t ES_NPCTeam(const entityState_t& es)
{
    return static_cast<npcteam_t>(es.teamowner);
}
inline void ES_SetNPCTeam(entityState_t& es, npcteam_t team)
{
    es.teamowner = std::to_underlying(team);
}

// An entity state's legsAnim and torsoAnim, networked integers: the animations of a player or an NPC, the blade number of a
// saber event (legsAnim), the end and start frames of an EF_G2ANIMATING entity
[[nodiscard]] inline animNumber_t ES_LegsAnim(const entityState_t& es)
{
    return static_cast<animNumber_t>(es.legsAnim);
}
[[nodiscard]] inline animNumber_t ES_TorsoAnim(const entityState_t& es)
{
    return static_cast<animNumber_t>(es.torsoAnim);
}
inline void ES_SetLegsAnim(entityState_t& es, animNumber_t anim)
{
    es.legsAnim = std::to_underlying(anim);
}
inline void ES_SetTorsoAnim(entityState_t& es, animNumber_t anim)
{
    es.torsoAnim = std::to_underlying(anim);
}

// The player state's forceDodgeAnim, a networked integer: the animation of a dodge or a taunt (HANDEXTEND_DODGE,
// HANDEXTEND_TAUNT), a code of the get-up from a knockdown, a flag of the end of a throw
[[nodiscard]] inline animNumber_t PS_DodgeAnim(const playerState_t& ps)
{
    return static_cast<animNumber_t>(ps.forceDodgeAnim);
}
inline void PS_SetDodgeAnim(playerState_t& ps, animNumber_t anim)
{
    ps.forceDodgeAnim = std::to_underlying(anim);
}

enum class duelTeam_t {
    DUELTEAM_FREE,
    DUELTEAM_LONE,
    DUELTEAM_DOUBLE,

    DUELTEAM_SINGLE, // for regular duel matches (not power duel)
};

// Time between location updates
inline constexpr int TEAM_LOCATION_UPDATE_TIME = 1000;

// How many players on the overlay
inline constexpr int TEAM_MAXOVERLAY = 32;

// team task
enum class teamtask_t {
    TEAMTASK_NONE,
    TEAMTASK_OFFENSE,
    TEAMTASK_DEFENSE,
    TEAMTASK_PATROL,
    TEAMTASK_FOLLOW,
    TEAMTASK_RETRIEVE,
    TEAMTASK_ESCORT,
    TEAMTASK_CAMP
};

// means of death
enum class meansOfDeath_t {
    MOD_UNKNOWN,
    MOD_STUN_BATON,
    MOD_MELEE,
    MOD_SABER,
    MOD_BRYAR_PISTOL,
    MOD_BRYAR_PISTOL_ALT,
    MOD_BLASTER,
    MOD_TURBLAST,
    MOD_DISRUPTOR,
    MOD_DISRUPTOR_SPLASH,
    MOD_DISRUPTOR_SNIPER,
    MOD_BOWCASTER,
    MOD_REPEATER,
    MOD_REPEATER_ALT,
    MOD_REPEATER_ALT_SPLASH,
    MOD_DEMP2,
    MOD_DEMP2_ALT,
    MOD_FLECHETTE,
    MOD_FLECHETTE_ALT_SPLASH,
    MOD_ROCKET,
    MOD_ROCKET_SPLASH,
    MOD_ROCKET_HOMING,
    MOD_ROCKET_HOMING_SPLASH,
    MOD_THERMAL,
    MOD_THERMAL_SPLASH,
    MOD_TRIP_MINE_SPLASH,
    MOD_TIMED_MINE_SPLASH,
    MOD_DET_PACK_SPLASH,
    MOD_VEHICLE,
    MOD_CONC,
    MOD_CONC_ALT,
    MOD_FORCE_DARK,
    MOD_SENTRY,
    MOD_WATER,
    MOD_SLIME,
    MOD_LAVA,
    MOD_CRUSH,
    MOD_TELEFRAG,
    MOD_FALLING,
    MOD_SUICIDE,
    MOD_TARGET_LASER,
    MOD_TRIGGER_HURT,
    MOD_TEAM_CHANGE,
    // AURELIO: when/if you put this back in, remember to make a case for it in all the other places where
    // mod's are checked. Also, it probably isn't the most elegant solution for what you want - just add
    // a frag back to the player after you call the player_die (and keep a local of his pre-death score to
    // make sure he actually lost points, there may be cases where you don't lose points on changing teams
    // or suiciding, and so you would actually be giving him a point) -Rich
    //  I put it back in for now, if it becomes a problem we'll work around it later (it shouldn't though)...
    MOD_MAX
};
template <> inline constexpr bool enableEnumArithmetic<meansOfDeath_t> = true;

//---------------------------------------------------------

// gitem_t->type
enum class itemType_t {
    IT_BAD,
    IT_WEAPON,   // EFX: rotate + upscale + minlight
    IT_AMMO,     // EFX: rotate
    IT_ARMOR,    // EFX: rotate + minlight
    IT_HEALTH,   // EFX: static external sphere + rotating internal
    IT_POWERUP,  // instant on, timer based
                 // EFX: rotate + external ring that rotates
    IT_HOLDABLE, // single use, holdable item
                 // EFX: rotate + bob
    IT_PERSISTANT_POWERUP,
    IT_TEAM
};

inline constexpr int MAX_ITEM_MODELS = 4;

typedef struct gitem_s {
    const char* classname; // spawning name
    const char* pickup_sound;
    const char* world_model[MAX_ITEM_MODELS];
    const char* view_model;
    const char* icon;
    //	char		*pickup_name;	// for printing on pickup

    int quantity;      // for ammo how much, or duration of powerup
    itemType_t giType; // IT_* flags

    int giTag;

    const char* precaches; // string of all models and images this item will use
    const char* sounds;    // string of all sounds this item will use
    const char* description;
} gitem_t;

// What an item's giTag holds, by its giType: the one conversion of the cell
[[nodiscard]] inline ammo_t GI_Ammo(const gitem_t& item)
{
    return static_cast<ammo_t>(item.giTag);
}
[[nodiscard]] inline weapon_t GI_Weapon(const gitem_t& item)
{
    return static_cast<weapon_t>(item.giTag);
}
[[nodiscard]] inline powerup_t GI_Powerup(const gitem_t& item)
{
    return static_cast<powerup_t>(item.giTag);
}
[[nodiscard]] inline holdable_t GI_Holdable(const gitem_t& item)
{
    return static_cast<holdable_t>(item.giTag);
}

// included in both the game dll and the client

extern gitem_t bg_itemlist[];
extern int bg_numItems;

float vectoyaw(const vec3_t vec);

gitem_t* BG_FindItem(const char* classname);
gitem_t* BG_FindItemForWeapon(weapon_t weapon);
bool BG_FiresFromMuzzle(weapon_t weapon, bool altFire);
gitem_t* BG_FindItemForPowerup(powerup_t pw);
gitem_t* BG_FindItemForHoldable(holdable_t pw);
#define ITEM_INDEX(x) ((x) - bg_itemlist)

bool BG_CanItemBeGrabbed(gametype_t gametype, const entityState_t* ent, const playerState_t* ps);

inline constexpr int SABER_BLOCK_DUR = 150; // number of milliseconds a block animation should take.

// g_dmflags->integer flags
enum class dmFlags_t {
    DF_NONE = 0,
    DF_NO_FALLING = 8,
    DF_FIXED_FOV = 16,
    DF_NO_FOOTSTEPS = 32,
};
template <> inline constexpr bool enableEnumFlags<dmFlags_t> = true;

// rwwRMG - added in CONTENTS_TERRAIN
//  content masks
inline constexpr contentsFlags_t MASK_ALL = contentsFlags_t::CONTENTS_ALL;
inline constexpr contentsFlags_t MASK_SOLID = contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_TERRAIN;
inline constexpr contentsFlags_t MASK_PLAYERSOLID =
    contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_PLAYERCLIP | contentsFlags_t::CONTENTS_BODY | contentsFlags_t::CONTENTS_TERRAIN;
inline constexpr contentsFlags_t MASK_NPCSOLID =
    contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_MONSTERCLIP | contentsFlags_t::CONTENTS_BODY | contentsFlags_t::CONTENTS_TERRAIN;
inline constexpr contentsFlags_t MASK_DEADSOLID = contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_PLAYERCLIP | contentsFlags_t::CONTENTS_TERRAIN;
inline constexpr contentsFlags_t MASK_WATER = contentsFlags_t::CONTENTS_WATER | contentsFlags_t::CONTENTS_LAVA | contentsFlags_t::CONTENTS_SLIME;
inline constexpr contentsFlags_t MASK_OPAQUE =
    contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_SLIME | contentsFlags_t::CONTENTS_LAVA | contentsFlags_t::CONTENTS_TERRAIN;
inline constexpr contentsFlags_t MASK_SHOT =
    contentsFlags_t::CONTENTS_SOLID | contentsFlags_t::CONTENTS_BODY | contentsFlags_t::CONTENTS_CORPSE | contentsFlags_t::CONTENTS_TERRAIN;

// entityType_t::ET_FX States (stored in modelindex2)

inline constexpr int FX_STATE_OFF = 0;
inline constexpr int FX_STATE_ONE_SHOT = 1;
inline constexpr int FX_STATE_ONE_SHOT_LIMIT = 10;
inline constexpr int FX_STATE_CONTINUOUS = 20;

//
// entityState_t->eType
//
enum class entityType_t {
    ET_GENERAL,
    ET_PLAYER,
    ET_ITEM,
    ET_MISSILE,
    ET_SPECIAL,  // rww - force fields
    ET_HOLOCRON, // rww - holocron icon displays
    ET_MOVER,
    ET_BEAM,
    ET_PORTAL,
    ET_SPEAKER,
    ET_PUSH_TRIGGER,
    ET_TELEPORT_TRIGGER,
    ET_INVISIBLE,
    ET_NPC, // ghoul2 player-like entity
    ET_TEAM,
    ET_BODY,
    ET_TERRAIN,
    ET_FX,

    ET_EVENTS // any of the EV_* events can be added freestanding
              // by setting eType to ET_EVENTS + eventNum
              // this avoids having to set eFlags and eventNum
};

// An event entity's eType is ET_EVENTS plus its event as an event field holds it (BG_PackEvent): written and
// read through these only
[[nodiscard]] inline entityType_t BG_EventEntityType(int packedEvent)
{
    return static_cast<entityType_t>(std::to_underlying(entityType_t::ET_EVENTS) + packedEvent);
}
[[nodiscard]] inline int BG_EventEntityEvent(entityType_t eType)
{
    return std::to_underlying(eType) - std::to_underlying(entityType_t::ET_EVENTS);
}

// Okay, here lies the much-dreaded Pat-created FSM movement chart...  Heretic II strikes again!
// Why am I inflicting this on you?  Well, it's better than hardcoded states.
// Ideally this will be replaced with an external file or more sophisticated move-picker
// once the game gets out of prototype stage.

// rww - Moved all this to bg_public so that we can access the saberMoveData stuff on the cgame
// which is currently used for determining if a saber trail should be rendered in a given frame
#ifdef LS_NONE
#undef LS_NONE
#endif

enum class saberMoveName_t {
    // totally invalid
    LS_INVALID = -1,
    // Invalid, or saber not armed
    LS_NONE = 0,

    // General movements with saber
    LS_READY,
    LS_DRAW,
    LS_PUTAWAY,

    // Attacks
    LS_A_TL2BR, // 4
    LS_A_L2R,
    LS_A_BL2TR,
    LS_A_BR2TL,
    LS_A_R2L,
    LS_A_TR2BL,
    LS_A_T2B,
    LS_A_BACKSTAB,
    LS_A_BACK,
    LS_A_BACK_CR,
    LS_ROLL_STAB,
    LS_A_LUNGE,
    LS_A_JUMP_T__B_,
    LS_A_FLIP_STAB,
    LS_A_FLIP_SLASH,
    LS_JUMPATTACK_DUAL,
    LS_JUMPATTACK_ARIAL_LEFT,
    LS_JUMPATTACK_ARIAL_RIGHT,
    LS_JUMPATTACK_CART_LEFT,
    LS_JUMPATTACK_CART_RIGHT,
    LS_JUMPATTACK_STAFF_LEFT,
    LS_JUMPATTACK_STAFF_RIGHT,
    LS_BUTTERFLY_LEFT,
    LS_BUTTERFLY_RIGHT,
    LS_A_BACKFLIP_ATK,
    LS_SPINATTACK_DUAL,
    LS_SPINATTACK,
    LS_LEAP_ATTACK,
    LS_SWOOP_ATTACK_RIGHT,
    LS_SWOOP_ATTACK_LEFT,
    LS_TAUNTAUN_ATTACK_RIGHT,
    LS_TAUNTAUN_ATTACK_LEFT,
    LS_KICK_F,
    LS_KICK_B,
    LS_KICK_R,
    LS_KICK_L,
    LS_KICK_S,
    LS_KICK_BF,
    LS_KICK_RL,
    LS_KICK_F_AIR,
    LS_KICK_B_AIR,
    LS_KICK_R_AIR,
    LS_KICK_L_AIR,
    LS_STABDOWN,
    LS_STABDOWN_STAFF,
    LS_STABDOWN_DUAL,
    LS_DUAL_SPIN_PROTECT,
    LS_STAFF_SOULCAL,
    LS_A1_SPECIAL,
    LS_A2_SPECIAL,
    LS_A3_SPECIAL,
    LS_UPSIDE_DOWN_ATTACK,
    LS_PULL_ATTACK_STAB,
    LS_PULL_ATTACK_SWING,
    LS_SPINATTACK_ALORA,
    LS_DUAL_FB,
    LS_DUAL_LR,
    LS_HILT_BASH,

    // starts
    LS_S_TL2BR, // 26
    LS_S_L2R,
    LS_S_BL2TR, // # Start of attack chaining to SLASH LR2UL
    LS_S_BR2TL, // # Start of attack chaining to SLASH LR2UL
    LS_S_R2L,
    LS_S_TR2BL,
    LS_S_T2B,

    // returns
    LS_R_TL2BR, // 33
    LS_R_L2R,
    LS_R_BL2TR,
    LS_R_BR2TL,
    LS_R_R2L,
    LS_R_TR2BL,
    LS_R_T2B,

    // transitions
    LS_T1_BR__R, // 40
    LS_T1_BR_TR,
    LS_T1_BR_T_,
    LS_T1_BR_TL,
    LS_T1_BR__L,
    LS_T1_BR_BL,
    LS_T1__R_BR, // 46
    LS_T1__R_TR,
    LS_T1__R_T_,
    LS_T1__R_TL,
    LS_T1__R__L,
    LS_T1__R_BL,
    LS_T1_TR_BR, // 52
    LS_T1_TR__R,
    LS_T1_TR_T_,
    LS_T1_TR_TL,
    LS_T1_TR__L,
    LS_T1_TR_BL,
    LS_T1_T__BR, // 58
    LS_T1_T___R,
    LS_T1_T__TR,
    LS_T1_T__TL,
    LS_T1_T___L,
    LS_T1_T__BL,
    LS_T1_TL_BR, // 64
    LS_T1_TL__R,
    LS_T1_TL_TR,
    LS_T1_TL_T_,
    LS_T1_TL__L,
    LS_T1_TL_BL,
    LS_T1__L_BR, // 70
    LS_T1__L__R,
    LS_T1__L_TR,
    LS_T1__L_T_,
    LS_T1__L_TL,
    LS_T1__L_BL,
    LS_T1_BL_BR, // 76
    LS_T1_BL__R,
    LS_T1_BL_TR,
    LS_T1_BL_T_,
    LS_T1_BL_TL,
    LS_T1_BL__L,

    // Bounces
    LS_B1_BR,
    LS_B1__R,
    LS_B1_TR,
    LS_B1_T_,
    LS_B1_TL,
    LS_B1__L,
    LS_B1_BL,

    // Deflected attacks
    LS_D1_BR,
    LS_D1__R,
    LS_D1_TR,
    LS_D1_T_,
    LS_D1_TL,
    LS_D1__L,
    LS_D1_BL,
    LS_D1_B_,

    // Reflected attacks
    LS_V1_BR,
    LS_V1__R,
    LS_V1_TR,
    LS_V1_T_,
    LS_V1_TL,
    LS_V1__L,
    LS_V1_BL,
    LS_V1_B_,

    // Broken parries
    LS_H1_T_, //
    LS_H1_TR,
    LS_H1_TL,
    LS_H1_BR,
    LS_H1_B_,
    LS_H1_BL,

    // Knockaways
    LS_K1_T_, //
    LS_K1_TR,
    LS_K1_TL,
    LS_K1_BR,
    LS_K1_BL,

    // Parries
    LS_PARRY_UP, //
    LS_PARRY_UR,
    LS_PARRY_UL,
    LS_PARRY_LR,
    LS_PARRY_LL,

    // Projectile Reflections
    LS_REFLECT_UP, //
    LS_REFLECT_UR,
    LS_REFLECT_UL,
    LS_REFLECT_LR,
    LS_REFLECT_LL,

    LS_MOVE_MAX //
};
template <> inline constexpr bool enableEnumArithmetic<saberMoveName_t> = true;

enum class saberQuadrant_t { Q_BR, Q_R, Q_TR, Q_T, Q_TL, Q_L, Q_BL, Q_B, Q_NUM_QUADS };
template <> inline constexpr bool enableEnumArithmetic<saberQuadrant_t> = true;

typedef struct saberMoveData_s {
    const char* name;
    animNumber_t animToUse;
    saberQuadrant_t startQuad;
    saberQuadrant_t endQuad;
    setAnimFlags_t animSetFlags;
    int blendTime;
    saberBlockType_t blocking;
    saberMoveName_t chain_idle;   // What move to call if the attack button is not pressed at the end of this anim
    saberMoveName_t chain_attack; // What move to call if the attack button (and nothing else) is pressed
    int trailLength;              // milliseconds
} saberMoveData_t;
extern EnumArray<saberMoveData_t, saberMoveName_t, saberMoveName_t::LS_MOVE_MAX> saberMoveData;

enum class saberType_t {
    SABER_NONE = 0,
    SABER_SINGLE,
    SABER_STAFF,
    SABER_DAGGER,
    SABER_BROAD,
    SABER_PRONG,
    SABER_ARC,
    SABER_SAI,
    SABER_CLAW,
    SABER_LANCE,
    SABER_STAR,
    SABER_TRIDENT,
    SABER_SITH_SWORD,
    NUM_SABERS
};

typedef struct saberTrail_s {
    // Actual trail stuff
    int inAction; // controls whether should we even consider starting one
    int duration; // how long each trail seg stays in existence
    int lastTime; // time a saber segement was last stored
    vec3_t base, dualbase;
    vec3_t tip, dualtip;

    // Marks stuff
    bool haveOldPos[2];
    vec3_t oldPos[2];
    vec3_t oldNormal[2]; // store this in case we don't have a connect-the-dots situation
                         //	..then we'll need the normal to project a mark blob onto the impact point
} saberTrail_t;

typedef struct bladeInfo_s {
    bool active;
    saber_colors_t color;
    float radius;
    float length, lengthMax, lengthOld;
    float desiredLength;
    vec3_t muzzlePoint, muzzlePointOld;
    vec3_t muzzleDir, muzzleDirOld;
    saberTrail_t trail;
    int storageTime;
    int extendDebounce;
} bladeInfo_t;
inline constexpr int MAX_BLADES = 8;

enum class saber_styles_t { SS_NONE = 0, SS_FAST, SS_MEDIUM, SS_STRONG, SS_DESANN, SS_TAVION, SS_DUAL, SS_STAFF, SS_NUM_SABER_STYLES };
template <> inline constexpr bool enableEnumArithmetic<saber_styles_t> = true;

// the strongest of the three single-saber styles a level of saber offence allows: fast at level 1, medium at 2,
// strong at 3 (none at 0)
[[nodiscard]] constexpr saber_styles_t BG_MaxSaberStyle(const forcePowerLevels_t offenceLevel)
{
    return static_cast<saber_styles_t>(std::to_underlying(offenceLevel));
}

#include <shared/qcommon/q_saberflags.h>

inline constexpr int SABER_NAME_LENGTH = 64;
typedef struct saberInfo_s {
    char name[SABER_NAME_LENGTH];     // entry in sabers.cfg, if any
    char fullName[SABER_NAME_LENGTH]; // the "Proper Name" of the saber, shown in UI
    saberType_t type;                 // none, single or staff
    char model[MAX_QPATH];            // hilt model
    qhandle_t skin;                   // registered skin id
    int soundOn;                      // game soundindex for turning on sound
    int soundLoop;                    // game soundindex for hum/loop sound
    int soundOff;                     // game soundindex for turning off sound
    int numBlades;
    bladeInfo_t blade[MAX_BLADES]; // blade info - like length, trail, origin, dir, etc.
    int stylesLearned;             // styles you get when you get this saber, if any
    int stylesForbidden;           // styles you cannot use with this saber, if any
    int maxChain;                  // how many moves can be chained in a row with this weapon (-1 is infinite, 0 is use default behavior)
    int forceRestrictions; // force powers that cannot be used while this saber is on (bitfield) - FIXME: maybe make this a limit on the max level, per force
                           // power, that can be used with this type?
    int lockBonus;         // in saberlocks, this type of saber pushes harder or weaker
    int parryBonus;        // added to strength of parry with this saber
    int breakParryBonus, breakParryBonus2; // added to strength when hit a parry
    int disarmBonus, disarmBonus2;         // added to disarm chance when win saberlock or have a good parry (knockaway)
    saber_styles_t singleBladeStyle;       // makes it so that you use a different style if you only have the first blade active

    // these values are global to the saber, like all of the ones above
    saberFlags_t saberFlags; // from SFL(2)_ list above
    saberFlags2_t saberFlags2;

    // done in cgame (client-side code)
    qhandle_t spinSound;     // none - if set, plays this sound as it spins when thrown
    qhandle_t swingSound[3]; // none - if set, plays one of these 3 sounds when swung during an attack - NOTE: must provide all 3!!!

    // done in game (server-side code)
    float moveSpeedScale; // 1.0 - you move faster/slower when using this saber
    float animSpeedScale; // 1.0 - plays normal attack animations faster/slower

    // done in both cgame and game (BG code)
    saberMoveName_t kataMove;         // LS_INVALID - if set, player will execute this move when they press both attack buttons at the same time
    saberMoveName_t lungeAtkMove;     // LS_INVALID - if set, player will execute this move when they crouch+fwd+attack
    saberMoveName_t jumpAtkUpMove;    // LS_INVALID - if set, player will execute this move when they jump+attack
    saberMoveName_t jumpAtkFwdMove;   // LS_INVALID - if set, player will execute this move when they jump+fwd+attack
    saberMoveName_t jumpAtkBackMove;  // LS_INVALID - if set, player will execute this move when they jump+back+attack
    saberMoveName_t jumpAtkRightMove; // LS_INVALID - if set, player will execute this move when they jump+rightattack
    saberMoveName_t jumpAtkLeftMove;  // LS_INVALID - if set, player will execute this move when they jump+left+attack
    animNumber_t readyAnim;           // ANIM_NONE - anim to use when standing idle
    animNumber_t drawAnim;            // ANIM_NONE - anim to use when drawing weapon
    animNumber_t putawayAnim;         // ANIM_NONE - anim to use when putting weapon away
    animNumber_t tauntAnim;           // ANIM_NONE - anim to use when hit "taunt"
    animNumber_t bowAnim;             // ANIM_NONE - anim to use when hit "bow"
    animNumber_t meditateAnim;        // ANIM_NONE - anim to use when hit "meditate"
    animNumber_t flourishAnim;        // ANIM_NONE - anim to use when hit "flourish"
    animNumber_t gloatAnim;           // ANIM_NONE - anim to use when hit "gloat"

    //***NOTE: you can only have a maximum of 2 "styles" of blades, so this next value, "bladeStyle2Start" is the number of the first blade to use these value
    // on... all blades before this use the normal values above, all blades at and after this number use the secondary values below***
    int bladeStyle2Start; // 0 - if set, blades from this number and higher use the following values (otherwise, they use the normal values already set)

    //***The following can be different for the extra blades - not setting them individually defaults them to the value for the whole saber (and first blade)***

    // done in cgame (client-side code)
    int trailStyle, trailStyle2;       // 0 - default (0) is normal, 1 is a motion blur and 2 is no trail at all (good for real-sword type mods)
    int g2MarksShader, g2MarksShader2; // none - if set, the game will use this shader for marks on enemies instead of the default "gfx/damage/saberglowmark"
    int g2WeaponMarkShader, g2WeaponMarkShader2; // none - if set, the game will ry to project this shader onto the weapon when it damages a person (good for a
                                                 // blood splatter on the weapon)
    qhandle_t hitSound[3], hit2Sound[3];         // none - if set, plays one of these 3 sounds when saber hits a person - NOTE: must provide all 3!!!
    qhandle_t blockSound[3],
        block2Sound[3]; // none - if set, plays one of these 3 sounds when saber/sword hits another saber/sword - NOTE: must provide all 3!!!
    qhandle_t bounceSound[3], bounce2Sound[3]; // none - if set, plays one of these 3 sounds when saber/sword hits a wall and bounces off (must set bounceOnWall
                                               // to 1 to use these sounds) - NOTE: must provide all 3!!!
    int blockEffect, blockEffect2; // none - if set, plays this effect when the saber/sword hits another saber/sword (instead of "saber/saber_block.efx")
    int hitPersonEffect, hitPersonEffect2; // none - if set, plays this effect when the saber/sword hits a person (instead of "saber/blood_sparks_mp.efx")
    int hitOtherEffect,
        hitOtherEffect2;           // none - if set, plays this effect when the saber/sword hits something else damagable (instead of "saber/saber_cut.efx")
    int bladeEffect, bladeEffect2; // none - if set, plays this effect at the blade tag

    // done in game (server-side code)
    float knockbackScale, knockbackScale2;   // 0 - if non-zero, uses damage done to calculate an appropriate amount of knockback
    float damageScale, damageScale2;         // 1 - scale up or down the damage done by the saber
    float splashRadius, splashRadius2;       // 0 - radius of splashDamage
    int splashDamage, splashDamage2;         // 0 - amount of splashDamage, 100% at a distance of 0, 0% at a distance = splashRadius
    float splashKnockback, splashKnockback2; // 0 - amount of splashKnockback, 100% at a distance of 0, 0% at a distance = splashRadius
} saberInfo_t;
inline constexpr int MAX_SABERS = 2;

bgEntity_t* PM_BGEntForNum(int num);
bool BG_KnockDownable(playerState_t* ps);
bool BG_LegalizedForcePowers(char* powerOut, size_t powerOutSize, forceMasteries_t maxRank, bool freeSaber, int teamForce, gametype_t gametype, int fpDisabled);

// given a boltmatrix, return in vec a normalised vector for the axis requested in flags
void BG_GiveMeVectorFromMatrix(mdxaBone_t* boltMatrix, orientations_t flags, vec3_t vec);

void BG_IK_MoveArm(void* ghoul2, int lHandBolt, int time, entityState_t* ent, animNumber_t basePose, vec3_t desiredPos, bool* ikInProgress, vec3_t origin,
                   vec3_t angles, vec3_t scale, int blendTime, bool forceHalt);

// the spine's correction for the torso's motion bone (BG_G2ClientSpineAngles), kept from one pose to the next
// (q_spine_correction.h), with the animations whose changes start its blends
using bgSpineCorrection_t = SpineCorrectionAnims<animNumber_t>;

// the time a model's blend from one animation to the next takes in milliseconds: none into or out of a death, 200 for a
// flip, 100 otherwise; the cgame's rule (CG_SetLerpFrameAnimation), the server's too (G_UpdateClientAnims)
int BG_AnimBlendTime(animNumber_t oldAnim, animNumber_t newAnim);

// the blend of a saber lock's frames, on the server and the cgame
constexpr int SABER_LOCK_BLEND_TIME = 150;

// What one half of a model was last set to play (BG_G2UpdateAnims): the legs' bone (model_root) or the torso's
// (lower_lumbar, with the Motion bone), its animation, its restart flag, the speed given to Ghoul2 and the time it was set
// at, and whether they are set on the bone: none before the first set, nor while a saber lock's frame holds the bones
struct bgG2AnimPart_t {
    animNumber_t anim;
    bool flip;
    float speed;
    int time;
    bool set;
};

// What a model's bones were last set to play: its legs, its torso and a saber lock's frame (0: none)
struct bgG2Anims_t {
    bgG2AnimPart_t legs;
    bgG2AnimPart_t torso;
    int lockFrame;
};

// The state of a player or an NPC that its model's animations follow: the server's player state, the client's snapshot
struct bgG2AnimState_t {
    int clientNum; // its sabers (BG_SaberStartTransAnim)
    int localAnimIndex;
    bool noLumbar;
    bool vehicle; // only the root bone animated
    animNumber_t legsAnim;
    animNumber_t torsoAnim;
    bool legsFlip;
    bool torsoFlip;
    int lockFrame; // a saber lock's frame, 0 when none
    int forcePowersActive;
    weapon_t weapon;
    saber_styles_t saberStyle;
    int brokenLimbs;
};

// Sets a model's bones to the animations of its state, on the server at each tick and in the cgame at each frame. A half
// whose animation, restart or speed changed is set at the tick the state shows the change at (its animation's time, or
// speedTime for a change of the speed alone): from its first
// frame; at the other half's frame when the other half already plays the same animation and goes on with it (the halves
// of a whole-body animation kept in step); at its own frame when only its speed changed. A saber lock's frame is set when
// it changes, the halves set again when the lock ends. The speeds are the movement code's (BG_SetAnimFinal's timers); the
// blends BG_AnimBlendTime's when animBlend.
void BG_G2UpdateAnims(void* ghoul2, bgG2Anims_t* played, const bgG2AnimState_t& st, int legsTime, int torsoTime, int speedTime, int lockTime, bool animBlend);

void BG_G2PlayerSwing(entityState_t* cent, const vec3_t cent_lerpOrigin, const vec3_t cent_lerpAngles, const entityState_t* emplaced, bool* tPitching,
                      bool* lYawing, float* tPitchAngle, float* lYawAngle, int frametime);

// A player's legs' yaw and torso's pitch as they swing from tick to tick (BG_G2PlayerSwing), whether each is swinging,
// whether they were swung, the tick they were swung to and the player's teleport bit then
struct bgPlayerSwing_t {
    float legsYaw;
    float torsoPitch;
    bool legsYawing;
    bool torsoPitching;
    bool swung;
    int time;
    entityFlags_t teleport;
};

// the pause after which the swings start again from the view (the server's FRAMETIME, g_local.h)
inline constexpr int SWING_RESTART_MSEC = 100;

// The swings at the tick `time`, from those of the tick they were swung to: started again from the view (an NPC's
// torso level) at the first, after a teleport or after a pause longer than 100 ms, then swung over one tick; the server
// swings each player at each tick, the client each other player at each snapshot's tick. true when started again.
bool BG_G2PlayerSwingTo(bgPlayerSwing_t* swing, entityState_t* cent, const vec3_t origin, const vec3_t viewAngles, const entityState_t* emplaced, int time);
void BG_G2PlayerAngles(void* ghoul2, int motionBolt, entityState_t* cent, int time, vec3_t cent_lerpOrigin, vec3_t cent_lerpAngles, matrix3_t legs,
                       vec3_t legsAngles, float* tYawAngle, const float* tPitchAngle, const float* lYawAngle, vec3_t turAngles, vec3_t modelScale,
                       animNumber_t ciLegs, animNumber_t ciTorso, int* corrTime, vec3_t lookAngles, vec3_t lastHeadAngles, int lookTime,
                       entityState_t* emplaced, int* crazySmoothFactor, bgSpineCorrection_t* spineCorrection, int poseTime, bool animBlend);
void BG_G2ATSTAngles(void* ghoul2, int time, vec3_t cent_lerpAngles);

// BG anim utility functions:

int BG_AnimLength(int index, animNumber_t anim);

bool BG_InSpecialJump(animNumber_t anim);
bool BG_InSaberStandAnim(animNumber_t anim);
bool BG_InReboundJump(animNumber_t anim);
bool BG_InReboundHold(animNumber_t anim);
bool BG_InReboundRelease(animNumber_t anim);
bool BG_InBackFlip(animNumber_t anim);
bool BG_DirectFlippingAnim(animNumber_t anim);
bool BG_SaberInAttack(saberMoveName_t move);
bool BG_SaberInSpecial(saberMoveName_t move);
bool BG_KickMove(saberMoveName_t move);
bool BG_SaberInIdle(saberMoveName_t move);
bool BG_FlippingAnim(animNumber_t anim);
bool BG_SpinningSaberAnim(animNumber_t anim);
bool BG_SaberInSpecialAttack(animNumber_t anim);
bool BG_SaberInKata(saberMoveName_t saberMove);
bool BG_InKataAnim(animNumber_t anim);
bool BG_KickingAnim(animNumber_t anim);
int BG_InGrappleMove(animNumber_t anim);
saberMoveName_t BG_BrokenParryForAttack(saberMoveName_t move);
saberMoveName_t BG_BrokenParryForParry(saberMoveName_t move);
saberMoveName_t BG_KnockawayForParry(saberBlockedType_t move);
bool BG_InRoll(playerState_t* ps, animNumber_t anim);
bool BG_InDeathAnim(animNumber_t anim);
bool BG_InSaberLockOld(animNumber_t anim);
bool BG_InSaberLock(animNumber_t anim);

void BG_FixSaberMoveData(void);
void BG_FixWeaponAttackAnim(void);

void BG_SaberStartTransAnim(int clientNum, saber_styles_t saberAnimLevel, weapon_t weapon, animNumber_t anim, float* animSpeed, int broken);

void BG_ForcePowerDrain(playerState_t* ps, forcePowers_t forcePower, int overrideAmt);

void BG_EvaluateTrajectory(const trajectory_t* tr, int atTime, vec3_t result);
void BG_EvaluateTrajectoryDelta(const trajectory_t* tr, int atTime, vec3_t result);

void BG_AddPredictableEventToPlayerstate(entity_event_t newEvent, int eventParm, playerState_t* ps);

void BG_TouchJumpPad(playerState_t* ps, entityState_t* jumppad);

void BG_PlayerStateToEntityState(playerState_t* ps, entityState_t* s, bool snap);
void BG_PlayerStateToEntityStateExtraPolate(playerState_t* ps, entityState_t* s, int time, bool snap);

bool BG_PlayerTouchesItem(playerState_t* ps, entityState_t* item, int atTime);

void BG_InitAnimsets(void);
void BG_ClearAnimsets(void);
int BG_ParseAnimationFile(const char* filename, animSet_t* animSet, bool isHumanoid);
#ifndef _GAME
int BG_ParseAnimationEvtFile(const char* as_filename, int animFileIndex, int eventFileIndex);
#endif

bool BG_HasAnimation(int animIndex, animNumber_t animation);
std::optional<animNumber_t> BG_PickAnim(int animIndex, animNumber_t minAnim, animNumber_t maxAnim);

int BG_GetItemIndexByTag(int tag, itemType_t type);
int BG_GetItemIndexByTag(holdable_t item);
int BG_GetItemIndexByTag(weapon_t weapon);

bool BG_IsItemSelectable(playerState_t* ps, holdable_t item);

bool BG_HasYsalamiri(gametype_t gametype, playerState_t* ps);
bool BG_CanUseFPNow(gametype_t gametype, playerState_t* ps, int time, forcePowers_t power);

void* BG_Alloc(int size);
void* BG_AllocUnaligned(int size);
void* BG_TempAlloc(int size);
void BG_TempFree(int size);
char* BG_StringAlloc(const char* source);
bool BG_OutOfMemory(void);

void BG_BLADE_ActivateTrail(bladeInfo_t* blade, float duration);
void BG_BLADE_DeactivateTrail(bladeInfo_t* blade, float duration);
void BG_SaberStyleForSabers(playerState_t* ps, saberInfo_t* saber, int siegeClass, gametype_t gametype); // bg_saberLoad.cpp
void BG_VehicleMoveCmd(usercmd_t* cmd, const usercmd_t& vehicleCmd, buttonFlags_t pilotButtons);         // bg_pmove.cpp
void BG_SI_Activate(saberInfo_t* saber);
void BG_SI_Deactivate(saberInfo_t* saber);
void BG_SI_BladeActivate(saberInfo_t* saber, int iBlade, bool bActive);
bool BG_SI_Active(saberInfo_t* saber);
void BG_SI_SetLength(saberInfo_t* saber, float length);
void BG_SI_SetDesiredLength(saberInfo_t* saber, float len, int bladeNum);
void BG_SI_SetLengthGradual(saberInfo_t* saber, int time);
float BG_SI_Length(saberInfo_t* saber);
float BG_SI_LengthMax(saberInfo_t* saber);
void BG_SI_ActivateTrail(saberInfo_t* saber, float duration);
void BG_SI_DeactivateTrail(saberInfo_t* saber, float duration);
extern void BG_AttachToRancor(void* ghoul2, float rancYaw, vec3_t rancOrigin, int time, qhandle_t* modelList, vec3_t modelScale, bool inMouth,
                              vec3_t out_origin, vec3_t out_angles, matrix3_t out_axis);
void BG_ClearRocketLock(playerState_t* ps);

extern EnumArray<animNumber_t, weapon_t, weapon_t::WP_NUM_WEAPONS> WeaponReadyAnim;
extern EnumArray<animNumber_t, weapon_t, weapon_t::WP_NUM_WEAPONS> WeaponAttackAnim;

extern EnumArray<int, forcePowers_t, forcePowers_t::NUM_FORCE_POWERS> forcePowerDarkLight;

inline constexpr int MAX_ARENAS = 1024;
inline constexpr int MAX_ARENAS_TEXT = 8192;

inline constexpr int MAX_BOTS = 1024;
inline constexpr int MAX_BOTS_TEXT = 8192;

inline constexpr int HYPERSPACE_TIME = 4000; // For hyperspace triggers
inline constexpr float HYPERSPACE_TELEPORT_FRAC = 0.75f;
inline constexpr float HYPERSPACE_SPEED = 10000.0f; // was 30000

extern const EnumArray<const char*, gametype_t, gametype_t::GT_MAX_GAME_TYPE> gametypeStringShort;
const char* BG_GetGametypeString(gametype_t gametype);
gametype_t BG_GetGametypeForString(const char* gametype);
