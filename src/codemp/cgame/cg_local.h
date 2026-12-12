/*
===========================================================================
Copyright (C) 1999 - 2005, Id Software, Inc.
Copyright (C) 2000 - 2013, Raven Software, Inc.
Copyright (C) 2001 - 2013, Activision, Inc.
Copyright (C) 2005 - 2015, ioquake3 contributors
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

#include <optional>

#include <qcommon/q_shared.h>
#include <rd-common/tr_types.h>
#include <game/bg_public.h>
#include "cg_public.h"
#include <shared/cgame/cg_rumble.h>
#include <shared/cgame/cg_sound.h>

// The entire cgame module is unloaded and reloaded on each level change,
// so there is NO persistant data between levels on the client side.
// If you absolutely need something stored, it can either be kept
// by the server in the server stored userinfos, or stashed in a cvar.

inline constexpr int POWERUP_BLINKS = 5;

inline constexpr int POWERUP_BLINK_TIME = 1000;
inline constexpr int FADE_TIME = 200;
inline constexpr int DAMAGE_DEFLECT_TIME = 100;
inline constexpr int DAMAGE_RETURN_TIME = 400;
inline constexpr int DAMAGE_TIME = 500;
inline constexpr int LAND_DEFLECT_TIME = 150;
inline constexpr int LAND_RETURN_TIME = 300;
inline constexpr int STEP_TIME = 200;
inline constexpr int DUCK_TIME = 100;
inline constexpr int WEAPON_SELECT_TIME = 1400;
inline constexpr int ITEM_SCALEUP_TIME = 1000;

// Zoom vars
inline constexpr float MAX_ZOOM_FOV = 3.0f;
inline constexpr float ZOOM_OUT_TIME = 100.0f;

inline constexpr int ITEM_BLOB_TIME = 200;
inline constexpr int MUZZLE_FLASH_TIME = 20;
inline constexpr int SINK_TIME = 1000; // time for fragments to sink into ground before going away
inline constexpr int ATTACKER_HEAD_TIME = 10000;
inline constexpr int REWARD_TIME = 3000;

inline constexpr int MAX_STEP_CHANGE = 32;

inline constexpr int MAX_VERTS_ON_POLY = 10;
inline constexpr int MAX_MARK_POLYS = 256;

inline constexpr int STAT_MINUS = 10; // num frame for '-' stats digit

inline constexpr int ICON_SIZE = 48;

// very large characters

#include <shared/qcommon/q_gamesets.h>

inline constexpr int TEAM_OVERLAY_MAXNAME_WIDTH = 32;
inline constexpr int TEAM_OVERLAY_MAXLOCATION_WIDTH = 64;

inline constexpr int WAVE_AMPLITUDE = 1;
inline constexpr double WAVE_FREQUENCY = 0.4;

enum class footstep_t {
    FOOTSTEP_STONEWALK,
    FOOTSTEP_STONERUN,
    FOOTSTEP_METALWALK,
    FOOTSTEP_METALRUN,
    FOOTSTEP_PIPEWALK,
    FOOTSTEP_PIPERUN,
    FOOTSTEP_SPLASH,
    FOOTSTEP_WADE,
    FOOTSTEP_SWIM,
    FOOTSTEP_SNOWWALK,
    FOOTSTEP_SNOWRUN,
    FOOTSTEP_SANDWALK,
    FOOTSTEP_SANDRUN,
    FOOTSTEP_GRASSWALK,
    FOOTSTEP_GRASSRUN,
    FOOTSTEP_DIRTWALK,
    FOOTSTEP_DIRTRUN,
    FOOTSTEP_MUDWALK,
    FOOTSTEP_MUDRUN,
    FOOTSTEP_GRAVELWALK,
    FOOTSTEP_GRAVELRUN,
    FOOTSTEP_RUGWALK,
    FOOTSTEP_RUGRUN,
    FOOTSTEP_WOODWALK,
    FOOTSTEP_WOODRUN,

    FOOTSTEP_TOTAL
};

enum class impactSound_t { IMPACTSOUND_DEFAULT, IMPACTSOUND_METAL, IMPACTSOUND_FLESH };

//=================================================

// player entities need to track more information
// than any other type of entity.

// note that not every player entity is a client entity,
// because corpses after respawn are outside the normal
// client numbering range

// when changing animation, set animationTime to frameTime + lerping time
// The current lerp will finish out, then it will lerp to the new animation
typedef struct lerpFrame_s {
    int oldFrame;
    int oldFrameTime; // time when ->oldFrame was exactly on

    int frame;
    int frameTime; // time when ->frame will be exactly on

    float backlerp;

    bool lastFlip; // if does not match torsoFlip/legsFlip, restart the anim.

    float yawAngle;
    bool yawing;
    float pitchAngle;
    bool pitching;

    float yawSwingDif;

    int animationNumber;
    animation_t* animation;
    int animationTime; // time when the first frame of the animation will be exact

    float animationSpeed; // scale the animation speed
    float animationTorsoSpeed;

    bool torsoYawing;
} lerpFrame_t;

// a lerp frame's animationNumber: the animation of a player or an NPC, the frame of an EF_G2ANIMATING entity (cg_ents.cpp)
[[nodiscard]] inline animNumber_t LF_Anim(const lerpFrame_t& lf)
{
    return static_cast<animNumber_t>(lf.animationNumber);
}
inline void LF_SetAnim(lerpFrame_t& lf, animNumber_t anim)
{
    lf.animationNumber = std::to_underlying(anim);
}

typedef struct playerEntity_s {
    lerpFrame_t legs, torso, flag;
    int painTime;
    int painDirection; // flip from 0 to 1
    int lightningFiring;

    // machinegun spinning
    float barrelAngle;
    int barrelTime;
    bool barrelSpinning;
} playerEntity_t;

//=================================================

// each client has an associated clientInfo_t
// that contains media references necessary to present the
// client model and other color coded effects
// this is regenerated each time a client's configstring changes,
// usually as a result of a userinfo (name, model, etc) change
inline constexpr int MAX_CUSTOM_COMBAT_SOUNDS = 40;
inline constexpr int MAX_CUSTOM_EXTRA_SOUNDS = 40;
inline constexpr int MAX_CUSTOM_JEDI_SOUNDS = 40;
// MAX_CUSTOM_SIEGE_SOUNDS defined in bg_public.h
inline constexpr int MAX_CUSTOM_DUEL_SOUNDS = 40;

inline constexpr int MAX_CUSTOM_SOUNDS = 40; // rww - Note that for now these must all be the same, because of the way I am
                                             // cycling through them and comparing for custom sounds.

typedef struct clientInfo_s {
    bool infoValid;

    float colorOverride[3];

    saberInfo_t saber[MAX_SABERS];
    void* ghoul2Weapons[MAX_SABERS];

    char saberName[64];
    char saber2Name[64];

    char name[MAX_QPATH];
    char cleanname[MAX_QPATH];
    team_t team;

    duelTeam_t duelTeam;

    int botSkill; // -1 = not bot, 0-5 = bot

    int frame;

    vec3_t color1;
    vec3_t color2;

    int icolor1;
    int icolor2;

    int score;    // updated by score servercmds
    int location; // location index for team mode
    int health;   // you only get this info about your teammates
    int armor;
    weapon_t curWeapon;

    int handicap;
    int wins, losses; // in tourney mode

    teamtask_t teamTask; // task in teamplay (offence/defence)
    bool teamLeader;     // true when this is a team leader

    int powerups; // so can display quad/flag status

    int medkitUsageTime;

    int breathPuffTime;

    // when clientinfo is changed, the loading of models/skins/sounds
    // can be deferred until you are dead, to prevent hitches in
    // gameplay
    char modelName[MAX_QPATH];
    char skinName[MAX_QPATH];
    //	char			headModelName[MAX_QPATH];
    //	char			headSkinName[MAX_QPATH];
    char forcePowers[MAX_QPATH];
    //	char			redTeam[MAX_TEAMNAME];
    //	char			blueTeam[MAX_TEAMNAME];

    char teamName[MAX_TEAMNAME];

    int corrTime;
    bgSpineCorrection_t spineCorrection; // the spine's correction kept from one frame to the next (BG_G2PlayerAngles)

    vec3_t lastHeadAngles;
    int lookTime;

    int brokenLimbs;

    bool deferred;

    bool newAnims;   // true if using the new mission pack animations
    bool fixedlegs;  // true if legs yaw is always the same as torso yaw
    bool fixedtorso; // true if torso never changes yaw

    vec3_t headOffset; // move head in icon views
    // footstep_t		footsteps;
    gender_t gender; // from model

    qhandle_t legsModel;
    qhandle_t legsSkin;

    qhandle_t torsoModel;
    qhandle_t torsoSkin;

    // qhandle_t		headModel;
    // qhandle_t		headSkin;

    void* ghoul2Model;

    qhandle_t modelIcon;

    qhandle_t bolt_rhand;
    qhandle_t bolt_lhand;

    qhandle_t bolt_head;

    qhandle_t bolt_motion;

    qhandle_t bolt_llumbar;

    int siegeIndex;
    team_t siegeDesiredTeam;

    sfxHandle_t sounds[MAX_CUSTOM_SOUNDS];
    sfxHandle_t combatSounds[MAX_CUSTOM_COMBAT_SOUNDS];
    sfxHandle_t extraSounds[MAX_CUSTOM_EXTRA_SOUNDS];
    sfxHandle_t jediSounds[MAX_CUSTOM_JEDI_SOUNDS];
    sfxHandle_t siegeSounds[MAX_CUSTOM_SIEGE_SOUNDS];
    sfxHandle_t duelSounds[MAX_CUSTOM_DUEL_SOUNDS];

    animNumber_t legsAnim;
    animNumber_t torsoAnim;

    float facial_blink; // time before next blink. If a minus value, we are in blink mode
    float facial_frown; // time before next frown. If a minus value, we are in frown mode
    float facial_aux;   // time before next aux. If a minus value, we are in aux mode

    int superSmoothTime; // do crazy amount of smoothing

} clientInfo_t;

// rww - cheap looping sound struct
inline constexpr int MAX_CG_LOOPSOUNDS = 8;

typedef struct cgLoopSound_s {
    int entityNum;
    vec3_t origin;
    sfxHandle_t sfx;
    sound::SoundClass soundClass;
} cgLoopSound_t;

// a player's or an NPC's state at a snapshot as the server sent it, which the extrapolation past the newest snapshot starts
// from (CG_ExtrapolatePlayer): the drawn states hold the place as a sample (TR_INTERPOLATE), this one keeps the trajectory
struct playerExtrapState_t {
    trajectory_t pos;     // TR_LINEAR_STOP from the command's time, with the velocity (BG_PlayerStateToEntityStateExtraPolate)
    vec3_t angles;        // apos.trBase
    bool set;             // received: none yet before a player's or an NPC's first state
    int time;             // the snapshot's serverTime
    int groundEntityNum;  // ENTITYNUM_NONE in the air
    int solid;            // the box (DecodeSolidBox)
    entityFlags_t eFlags; // EF_TELEPORT_BIT toggles at a teleport or a respawn
};

// centity_t have a direct corespondence with gentity_t in the game, but
// only the entityState_t is directly communicated to the cgame
typedef struct centity_s {
    // This comment below is correct, but now m_pVehicle is the first thing in bg shared entity, so it goes first. - AReis
    // rww - entstate must be first, to correspond with the bg shared entity structure
    entityState_t currentState; // from cg.frame
    playerState_t* playerState; // ptr to playerstate if applicable (for bg ents)
    Vehicle_t* m_pVehicle;      // vehicle data
    void* ghoul2;               // g2 instance
    int localAnimIndex;         // index locally (game/cgame) to anim data for this skel
    vec3_t modelScale;          // needed for g2 collision

    // from here up must be unified with bgEntity_t -rww

    entityState_t nextState;                          // from cg.nextFrame, if available
    playerExtrapState_t extrapNewest, extrapPrevious; // a player's or an NPC's newest received state and the one before
    bool interpolate;                                 // true if next is valid to interpolate to
    bool currentValid;                                // true if cg.frame holds this entity

    int muzzleFlashTime;  // move to playerEntity?
    int muzzleEffectTime; // the muzzleFlashTime of the shot whose muzzle effect was played
    int previousEvent;
    //	int				teleportFlag;

    int trailTime; // so missile trails can handle dropped initial packets
    int dustTrailTime;
    int miscTime;

    vec3_t damageAngles;
    int damageTime;

    int snapShotTime; // last time this entity was found in a snapshot
    // the server time of the snapshot that first showed the legs' and the torso's animation (or its restart), what their
    // speeds depend on (the force powers, the saber's style, the weapon, a broken arm) and the saber lock's frame: the
    // server sets them at that tick, the drawing too
    int legsAnimTime;
    int torsoAnimTime;
    int animSpeedTime;
    int forceFrameTime;
    bool animTimesSet; // the four above dated: none before the first snapshot that shows the entity
    // a player's or an NPC's swings at the current snapshot's tick and at the next one's (CG_PlayerSwingAt), drawn between
    // the two as the server swings them at each tick; the local player's swing at each frame (pe)
    bgPlayerSwing_t swing;
    bgPlayerSwing_t nextSwing;
    bgG2Anims_t g2Anims; // what the model's bones play (BG_G2UpdateAnims)

    playerEntity_t pe;

    //	int				errorTime;		// decay the error from this time
    //	vec3_t			errorOrigin;
    //	vec3_t			errorAngles;

    //	bool		extrapolated;	// false if origin / angles is an interpolation
    //	vec3_t			rawOrigin;
    vec3_t rawAngles;

    vec3_t beamEnd;

    // exact interpolated position of entity on this frame
    vec3_t lerpOrigin;
    vec3_t lerpAngles;

#if 0
	//add up bone offsets until next client frame before adding them in
	bool		hasRagOffset;
	vec3_t			ragOffsets;
	int				ragOffsetTime;
#endif

    vec3_t ragLastOrigin;
    int ragLastOriginTime;

    bool noLumbar; // if true only do anims and things on model_root instead of lower_lumbar, this will be the case for some NPCs.
    bool noFace;

    // For keeping track of the current surface status in relation to the entitystate surface fields.
    int npcLocalSurfOn;
    int npcLocalSurfOff;

    int eventAnimIndex;

    clientInfo_t* npcClient; // dynamically allocated - always free it, and never stomp over it.

    // the weapon last heard switched to, for the saber's sounds of a weapon change: none before the entity is first
    // drawn (no sound for a player seen for the first time), no weapon after a join, a death or as a spectator (the
    // spawn's saber heard turning on)
    std::optional<weapon_t> weapon;
    int pickupDebounceTime; // an item's pickup was played until this time (against double pickups; it was kept in weapon)

    void* ghoul2weapon; // rww - pointer to ghoul2 instance of the current 3rd person weapon

    float radius;
    int boltInfo;

    // sometimes used as a bolt index, but these values are also used as generic values for clientside entities
    // at times
    int bolt1;
    int bolt2;
    int bolt3;
    int bolt4;

    float bodyHeight;

    int torsoBolt;

    vec3_t turAngles;

    // the angles the model was last drawn with (CG_Player: its legs'), which the Ghoul2 tests of the traces turn it to;
    // valid once drawn
    vec3_t modelAngles;
    bool modelAnglesDrawn;

    vec3_t frame_minus1;
    vec3_t frame_minus2;

    int frame_minus1_refreshed;
    int frame_minus2_refreshed;

    void* frame_hold; // pointer to a ghoul2 instance

    int frame_hold_time;
    int frame_hold_refreshed;

    void* grip_arm; // pointer to a ghoul2 instance

    int trickAlpha;
    int trickAlphaTime;

    int teamPowerEffectTime;
    int teamPowerType; // 0 regen, 1 heal, 2 drain, 3 absorb

    bool isRagging;
    bool ownerRagging;
    int overridingBones;

    int bodyFadeTime;
    vec3_t pushEffectOrigin;

    cgLoopSound_t loopingSound[MAX_CG_LOOPSOUNDS];
    int numLoopingSounds;

    int serverSaberHitIndex;
    int serverSaberHitTime;
    bool serverSaberFleshImpact; // true if flesh, false if anything else.

    bool ikStatus;

    bool saberWasInFlight;

    float smoothYaw;

    int uncloaking;
    bool cloaked;

    int vChatTime;
} centity_t;

//======================================================================

// local entities are created as a result of events or predicted actions,
// and live independently from all server transmitted entities

typedef struct markPoly_s {
    struct markPoly_s *prevMark, *nextMark;
    int time;
    qhandle_t markShader;
    bool alphaFade; // fade alpha instead of rgb
    float color[4];
    poly_t poly;
    polyVert_t verts[MAX_VERTS_ON_POLY];
} markPoly_t;

enum class leType_t {
    LE_MARK,
    LE_EXPLOSION,
    LE_SPRITE_EXPLOSION,
    LE_FADE_SCALE_MODEL, // currently only for Demp2 shock sphere
    LE_FRAGMENT,
    LE_PUFF,
    LE_MOVE_SCALE_FADE,
    LE_FALL_SCALE_FADE,
    LE_FADE_RGB,
    LE_SCALE_FADE,
    LE_SCOREPLUM,
    LE_OLINE,
    LE_SHOWREFENTITY,
    LE_LINE
};

#include <shared/qcommon/q_clientflags.h>

enum class leMarkType_t { LEMT_NONE, LEMT_BURN, LEMT_BLOOD }; // fragment local entities can leave marks on walls

enum class leBounceSoundType_t { LEBS_NONE, LEBS_BLOOD, LEBS_BRASS, LEBS_METAL, LEBS_ROCK }; // fragment local entities can make sounds on impacts

typedef struct localEntity_s {
    struct localEntity_s *prev, *next;
    leType_t leType;
    leFlags_t leFlags;

    int startTime;
    int endTime;
    int fadeInTime;

    float lifeRate; // 1.0 / (endTime - startTime)

    trajectory_t pos;
    trajectory_t angles;

    float bounceFactor; // 0.0 = no bounce, 1.0 = perfect
    int bounceSound;    // optional sound index to play upon bounce

    float alpha;
    float dalpha;

    int forceAlpha;

    float color[4];

    float radius;

    float light;
    vec3_t lightColor;

    leMarkType_t leMarkType; // mark to leave on fragment impact
    leBounceSoundType_t leBounceSoundType;

    union {
        struct {
            float radius;
            float dradius;
            vec3_t startRGB;
            vec3_t dRGB;
        } sprite;
        struct {
            float width;
            float dwidth;
            float length;
            float dlength;
            vec3_t startRGB;
            vec3_t dRGB;
        } trail;
        struct {
            float width;
            float dwidth;
            // Below are bezier specific.
            vec3_t control1; // initial position of control points
            vec3_t control2;
            vec3_t control1_velocity; // initial velocity of control points
            vec3_t control2_velocity;
            vec3_t control1_acceleration; // constant acceleration of control points
            vec3_t control2_acceleration;
        } line;
        struct {
            float width;
            float dwidth;
            float width2;
            float dwidth2;
            vec3_t startRGB;
            vec3_t dRGB;
        } line2;
        struct {
            float width;
            float dwidth;
            float width2;
            float dwidth2;
            float height;
            float dheight;
        } cylinder;
        struct {
            float width;
            float dwidth;
        } electricity;
        struct {
            // fight the power! open and close brackets in the same column!
            float radius;
            float dradius;
            bool (*thinkFn)(struct localEntity_s* le);
            vec3_t dir; // magnitude is 1, but this is oldpos - newpos right before the
                        // particle is sent to the renderer
            // may want to add something like particle::localEntity_s *le (for the particle's think fn)
        } particle;
        struct {
            bool dontDie;
            vec3_t dir;
            float variance;
            int delay;
            int nextthink;
            bool (*thinkFn)(struct localEntity_s* le);
            int data1;
            int data2;
        } spawner;
        struct {
            float radius;
        } fragment;
    } data;

    refEntity_t refEntity;
} localEntity_t;

//======================================================================

typedef struct score_s {
    int client;
    int score;
    int ping;
    int time;
    int scoreFlags;
    int powerUps;
    int accuracy;
    int impressiveCount;
    int excellentCount;
    int gauntletCount;
    int defendCount;
    int assistCount;
    int captures;
    bool perfect;
    team_t team;
} score_t;

// each WP_* weapon enum has an associated weaponInfo_t
// that contains media references necessary to present the
// weapon and its effects
typedef struct weaponInfo_s {
    bool registered;
    gitem_t* item;

    qhandle_t handsModel;  // the hands don't actually draw, they just position the weapon
    qhandle_t weaponModel; // this is the pickup model
    qhandle_t viewModel;   // this is the in-view model used by the player
    qhandle_t barrelModel;
    qhandle_t flashModel;

    vec3_t weaponMidpoint; // so it will rotate centered instead of by tag

    float flashDlight;
    vec3_t flashDlightColor;

    qhandle_t weaponIcon;
    qhandle_t ammoIcon;

    qhandle_t ammoModel;

    sfxHandle_t flashSound[4]; // fast firing weapons randomly choose
    sfxHandle_t firingSound;
    sfxHandle_t chargeSound;
    fxHandle_t muzzleEffect;
    qhandle_t missileModel;
    sfxHandle_t missileSound;
    void (*missileTrailFunc)(centity_t*, const struct weaponInfo_s* wi);
    float missileDlight;
    vec3_t missileDlightColor;
    int missileRenderfx;
    sfxHandle_t missileHitSound;

    sfxHandle_t altFlashSound[4];
    sfxHandle_t altFiringSound;
    sfxHandle_t altChargeSound;
    fxHandle_t altMuzzleEffect;
    qhandle_t altMissileModel;
    sfxHandle_t altMissileSound;
    void (*altMissileTrailFunc)(centity_t*, const struct weaponInfo_s* wi);
    float altMissileDlight;
    vec3_t altMissileDlightColor;
    int altMissileRenderfx;
    sfxHandle_t altMissileHitSound;

    sfxHandle_t selectSound;

    sfxHandle_t readySound;
    float trailRadius;
    float wiTrailTime;

} weaponInfo_t;

// each IT_* item has an associated itemInfo_t
// that constains media references necessary to present the
// item and its effects
typedef struct itemInfo_s {
    bool registered;
    qhandle_t models[MAX_ITEM_MODELS];
    qhandle_t icon;
    /*
    Ghoul2 Insert Start
    */
    void* g2Models[MAX_ITEM_MODELS];
    float radius[MAX_ITEM_MODELS];
    /*
    Ghoul2 Insert End
    */
} itemInfo_t;

typedef struct powerupInfo_s {
    int itemNum;
} powerupInfo_t;

inline constexpr int MAX_SKULLTRAIL = 10;

typedef struct skulltrail_s {
    vec3_t positions[MAX_SKULLTRAIL];
    int numpositions;
} skulltrail_t;

inline constexpr int MAX_REWARDSTACK = 10;
inline constexpr int MAX_SOUNDBUFFER = 20;

//======================================================================

// all cg.stepTime, cg.duckTime, cg.landTime, etc are set to cg.time when the action
// occurs, and they will have visible effects for #define STEP_TIME or whatever msec after

inline constexpr int MAX_PREDICTED_EVENTS = 16;

inline constexpr int MAX_CHATBOX_ITEMS = 5;
typedef struct chatBoxItem_s {
    char string[MAX_SAY_TEXT];
    int time;
    int lines;
} chatBoxItem_t;

typedef struct cg_s {
    int clientFrame; // incremented each frame

    int clientNum;

    bool demoPlayback;
    bool levelShot; // taking a level menu screenshot
    int deferredPlayerLoading;
    bool loading;             // don't defer players at initial startup
    bool intermissionStarted; // don't play voice rewards, because game will end shortly

    // there are only one or two snapshot_t that are relevent at a time
    int latestSnapshotNum;  // the number of snapshots the client system has received
    int latestSnapshotTime; // the time from latestSnapshotNum, so we don't need to read the snapshot yet

    snapshot_t* snap;     // cg.snap->serverTime <= cg.time
    snapshot_t* nextSnap; // cg.nextSnap->serverTime > cg.time, or nullptr
                          //	snapshot_t	activeSnapshots[2];

    float frameInterpolation; // (float)( cg.time - cg.frame->serverTime ) / (cg.nextFrame->serverTime - cg.frame->serverTime)

    bool mMapChange;

    bool thisFrameTeleport;
    bool nextFrameTeleport;

    int frametime; // cg.time - cg.oldTime

    int time;    // this is the time value that the client
                 // is rendering at.
    int oldTime; // time at last frame, used for missile trails and prediction checking

    int physicsTime; // the time the movers are placed at for the prediction: the tick of the snapshot it starts from,
                     // then of each predicted command (the server moves them at each tick)
    int cmdTime;     // the time the local player's state is drawn at: the engine's
                     // command clock, ahead of cg.time by the round trip and the interpolation delay, when the
                     // player is predicted; cg.time otherwise. The times the movement code puts in the player
                     // state (the weapon charge, the zoom, the rocket lock) are compared with it

    int timelimitWarnings; // 5 min, 1 min, overtime
    int fraglimitWarnings;

    bool mapRestart; // set on a map restart to set back the weapon

    bool renderingThirdPerson; // during deaths, chasecams, etc

    // prediction state
    bool hyperspace; // true if prediction has hit a trigger_teleport
    playerState_t predictedPlayerState;
    playerState_t predictedFullState; // the predicted state at the newest tick, before the drawing's interpolation
    playerState_t predictedVehicleState;

    // centity_t		predictedPlayerEntity;
    // rww - I removed this and made it use cg_entities[clnum] directly.

    bool validPPS; // clear until the first call to CG_PredictPlayerState
    int predictedErrorTime;
    vec3_t predictedError;

    int eventSequence;
    entity_event_t predictableEvents[MAX_PREDICTED_EVENTS];

    float stepChange; // for stair up smoothing
    int stepTime;

    float duckChange; // for duck viewheight smoothing
    int duckTime;

    float landChange; // for landing hard
    int landTime;

    // input state sent to server
    weapon_t weaponSelect;

    forcePowers_t forceSelect;
    std::optional<holdable_t> itemSelect; // none before the first selection

    // auto rotating items
    vec3_t autoAngles;
    matrix3_t autoAxis;
    vec3_t autoAnglesFast;
    matrix3_t autoAxisFast;

    // view rendering
    refdef_t refdef;

    // zoom key
    bool zoomed;
    int zoomTime;
    float zoomSensitivity;

    // information screen text during loading
    char infoScreenText[MAX_STRING_CHARS];

    // scoreboard
    int scoresRequestTime;
    int numScores;
    int selectedScore;
    int teamScores[2];
    score_t scores[MAX_CLIENTS];
    bool showScores;
    bool scoreBoardShowing;
    int scoreFadeTime;
    char killerName[MAX_NETNAME];
    char spectatorList[MAX_STRING_CHARS]; // list of names
    int spectatorLen;                     // length of list
    float spectatorWidth;                 // width in device units
    int spectatorTime;                    // next time to offset
    int spectatorPaintX;                  // current paint x
    int spectatorPaintX2;                 // current paint x
    int spectatorOffset;                  // current offset from start
    int spectatorPaintLen;                // current offset from start

    // skull trails
    skulltrail_t skulltrails[MAX_CLIENTS];

    // centerprinting
    int centerPrintTime;
    int centerPrintCharWidth;
    int centerPrintY;
    char centerPrint[1024];
    int centerPrintLines;

    int oldammo;
    int oldAmmoTime;

    // low ammo warning state
    int lowAmmoWarning; // 1 = low, 2 = empty

    // kill timers for carnage reward
    int lastKillTime;

    // crosshair client ID
    int crosshairClientNum;
    int crosshairClientTime;

    int crosshairVehNum;
    int crosshairVehTime;

    // powerup active flashing
    powerup_t powerupActive;
    int powerupTime;

    // attacking player
    int attackerTime;
    int voiceTime;

    // reward medals
    int rewardStack;
    int rewardTime;
    int rewardCount[MAX_REWARDSTACK];
    qhandle_t rewardShader[MAX_REWARDSTACK];
    qhandle_t rewardSound[MAX_REWARDSTACK];

    // sound buffer mainly for announcer sounds
    int soundBufferIn;
    int soundBufferOut;
    int soundTime;
    qhandle_t soundBuffer[MAX_SOUNDBUFFER];

    // for voice chat buffer
    int voiceChatTime;
    int voiceChatBufferIn;
    int voiceChatBufferOut;

    // warmup countdown
    int warmup;
    int warmupCount;

    //==========================

    int itemPickup;
    int itemPickupTime;
    int itemPickupBlendTime; // the pulse around the crosshair is timed seperately

    int weaponSelectTime;
    int weaponAnimation;
    int weaponAnimationTime;

    // blend blobs
    float damageTime;
    float damageX, damageY, damageValue;

    // status bar head
    float headYaw;
    float headEndPitch;
    float headEndYaw;
    int headEndTime;
    float headStartPitch;
    float headStartYaw;
    int headStartTime;

    // view movement
    float v_dmg_time;
    float v_dmg_pitch;
    float v_dmg_roll;

    vec3_t kick_angles; // weapon kicks
    int kick_time;
    vec3_t kick_origin;

    // temp working variables for player view
    float bobfracsin;
    int bobcycle;
    float xyspeed;
    int nextOrbitTime;

    // bool cameraMode;		// if rendering from a loaded camera
    int loadLCARSStage;

    int forceHUDTotalFlashTime;
    int forceHUDNextFlashTime;
    bool forceHUDActive; // Flag to show force hud is off/on

    // development tool
    refEntity_t testModelEntity;
    char testModelName[MAX_QPATH];
    bool testGun;

    int VHUDFlashTime;
    bool VHUDTurboFlag;

    // HUD stuff
    float HUDTickFlashTime;
    bool HUDArmorFlag;
    bool HUDHealthFlag;
    bool iconHUDActive;
    float iconHUDPercent;
    float iconSelectTime;
    float invenSelectTime;
    float forceSelectTime;

    vec3_t lastFPFlashPoint;

    /*
    Ghoul2 Insert Start
    */
    int testModel;
    // had to be moved so we wouldn't wipe these out with the memset - these have STL in them and shouldn't be cleared that way
    snapshot_t activeSnapshots[2];
    /*
    Ghoul2 Insert End
    */

    // used for communication with the engine
    union {
        char raw[MAX_CG_SHARED_BUFFER_SIZE];
        TCGPointContents pointContents;
        TCGVectorData vectorData;
        TCGGetBoltData getBoltData;
        TCGTrace trace;
        TCGG2Mark g2Mark;
        ragCallbackDebugBox_t rcbDebugBox;
        ragCallbackDebugLine_t rcbDebugLine;
        ragCallbackBoneSnap_t rcbBoneSnap;
        ragCallbackBoneInSolid_t rcbBoneInSolid;
        ragCallbackTraceLine_t rcbTraceLine;
        TCGMiscEnt miscEnt;
        autoMapInput_t autoMapInput;
        TCGCameraShake cameraShake;
    } sharedBuffer;

    short radarEntityCount;
    short radarEntities[MAX_CLIENTS + 16];

    short bracketedEntityCount;
    short bracketedEntities[MAX_CLIENTS + 16];

    float distanceCull;

    chatBoxItem_t chatItems[MAX_CHATBOX_ITEMS];
    int chatItemActive;

#if 0
	int					snapshotTimeoutTime;
#endif

    bool spawning;
    int numSpawnVars;
    char* spawnVars[MAX_SPAWN_VARS][2]; // key / value pairs
    int numSpawnVarChars;
    char spawnVarChars[MAX_SPAWN_VARS_CHARS];

} cg_t;

typedef struct forceTicPos_s {
    int x;
    int y;
    int width;
    int height;
    char* file;
    qhandle_t tic;
} forceTicPos_t;
extern forceTicPos_t forceTicPos[];
extern forceTicPos_t ammoTicPos[];

typedef struct cgscreffects_s {
    float FOV;
    float FOV2;

    float shake_intensity;
    int shake_duration;
    int shake_start;

    float music_volume_multiplier;
    int music_volume_time;
    bool music_volume_set;
} cgscreffects_t;

extern cgscreffects_t cgScreenEffects;

void CGCam_Shake(float intensity, int duration);
// the player's gamepad shaken (src/shared/cgame/cg_rumble.h), and shaken by a clash of sabers when it is on him
void CG_Rumble(const cg_rumble::Shake& shake);
void CG_SaberClashRumble(const vec3_t position);
void CGCam_SetMusicMult(float multiplier, int duration);

enum class chunkType_t {
    CHUNK_METAL1 = 0,
    CHUNK_METAL2,
    CHUNK_ROCK1,
    CHUNK_ROCK2,
    CHUNK_ROCK3,
    CHUNK_CRATE1,
    CHUNK_CRATE2,
    CHUNK_WHITE_METAL,
    NUM_CHUNK_TYPES
};
inline constexpr int NUM_CHUNK_MODELS = 4;

// all of the model, shader, and sound references that are
// loaded at gamestate time are stored in cgMedia_t
// Other media that can be tied to clients, weapons, or items are
// stored in the clientInfo_t, itemInfo_t, weaponInfo_t, and powerupInfo_t
typedef struct cgMedia_s {
    qhandle_t charsetShader;
    qhandle_t whiteShader;

    qhandle_t loadBarLED;
    qhandle_t loadBarLEDCap;
    qhandle_t loadBarLEDSurround;

    qhandle_t bryarFrontFlash;
    qhandle_t greenFrontFlash;
    qhandle_t lightningFlash;

    qhandle_t itemHoloModel;
    qhandle_t redFlagModel;
    qhandle_t blueFlagModel;

    qhandle_t teamStatusBar;

    qhandle_t deferShader;

    qhandle_t radarShader;
    qhandle_t siegeItemShader;
    qhandle_t mAutomapPlayerIcon;
    qhandle_t mAutomapRocketIcon;

    qhandle_t wireframeAutomapFrame_left;
    qhandle_t wireframeAutomapFrame_right;
    qhandle_t wireframeAutomapFrame_top;
    qhandle_t wireframeAutomapFrame_bottom;

    // Chunks
    EnumArray<qhandle_t[4], chunkType_t, chunkType_t::NUM_CHUNK_TYPES> chunkModels;
    sfxHandle_t chunkSound;
    sfxHandle_t grateSound;
    sfxHandle_t rockBreakSound;
    sfxHandle_t rockBounceSound[2];
    sfxHandle_t metalBounceSound[2];
    sfxHandle_t glassChunkSound;
    sfxHandle_t crateBreakSound[2];

    qhandle_t hackerIconShader;

    // Saber shaders
    //-----------------------------
    qhandle_t forceCoronaShader;

    qhandle_t redSaberGlowShader;
    qhandle_t redSaberCoreShader;
    qhandle_t orangeSaberGlowShader;
    qhandle_t orangeSaberCoreShader;
    qhandle_t yellowSaberGlowShader;
    qhandle_t yellowSaberCoreShader;
    qhandle_t greenSaberGlowShader;
    qhandle_t greenSaberCoreShader;
    qhandle_t blueSaberGlowShader;
    qhandle_t blueSaberCoreShader;
    qhandle_t purpleSaberGlowShader;
    qhandle_t purpleSaberCoreShader;
    qhandle_t saberBlurShader;
    qhandle_t swordTrailShader;

    qhandle_t yellowDroppedSaberShader;

    qhandle_t rivetMarkShader;

    qhandle_t teamRedShader;
    qhandle_t teamBlueShader;

    qhandle_t powerDuelAllyShader;

    qhandle_t balloonShader;
    qhandle_t vchatShader;
    qhandle_t connectionShader;

    qhandle_t crosshairShader[NUM_CROSSHAIRS];
    qhandle_t lagometerShader;
    qhandle_t backTileShader;

    qhandle_t numberShaders[11];
    qhandle_t smallnumberShaders[11];
    qhandle_t chunkyNumberShaders[11];

    qhandle_t electricBodyShader;
    qhandle_t electricBody2Shader;

    qhandle_t fsrMarkShader;
    qhandle_t fslMarkShader;
    qhandle_t fshrMarkShader;
    qhandle_t fshlMarkShader;

    qhandle_t refractionShader;

    qhandle_t cloakedShader;

    qhandle_t boltShader;

    qhandle_t shadowMarkShader;

    // glass shard shader
    qhandle_t glassShardShader;

    // wall mark shaders
    qhandle_t wakeMarkShader;

    // Pain view shader
    qhandle_t viewPainShader;
    qhandle_t viewPainShader_Shields;
    qhandle_t viewPainShader_ShieldsAndHealth;

    qhandle_t itemRespawningPlaceholder;
    qhandle_t itemRespawningRezOut;

    qhandle_t playerShieldDamage;
    qhandle_t protectShader;
    qhandle_t forceSightBubble;
    qhandle_t forceShell;
    qhandle_t sightShell;

    // Disruptor zoom graphics
    qhandle_t disruptorMask;
    qhandle_t disruptorInsert;
    qhandle_t disruptorLight;
    qhandle_t disruptorInsertTick;
    qhandle_t disruptorChargeShader;

    // Binocular graphics
    qhandle_t binocularCircle;
    qhandle_t binocularMask;
    qhandle_t binocularArrow;
    qhandle_t binocularTri;
    qhandle_t binocularStatic;
    qhandle_t binocularOverlay;

    // weapon effect models
    qhandle_t lightningExplosionModel;

    // explosion assets
    qhandle_t explosionModel;
    qhandle_t surfaceExplosionShader;

    qhandle_t disruptorShader;

    qhandle_t solidWhite;

    qhandle_t heartShader;

    // All the player shells
    qhandle_t ysaliredShader;
    qhandle_t ysaliblueShader;
    qhandle_t ysalimariShader;
    qhandle_t boonShader;
    qhandle_t endarkenmentShader;
    qhandle_t enlightenmentShader;
    qhandle_t invulnerabilityShader;

#ifdef JK2AWARDS
    // medals shown during gameplay
    qhandle_t medalImpressive;
    qhandle_t medalExcellent;
    qhandle_t medalGauntlet;
    qhandle_t medalDefend;
    qhandle_t medalAssist;
    qhandle_t medalCapture;
#endif

    // sounds
    sfxHandle_t selectSound;
    EnumArray<sfxHandle_t[4], footstep_t, footstep_t::FOOTSTEP_TOTAL> footsteps;

    sfxHandle_t winnerSound;
    sfxHandle_t loserSound;

    sfxHandle_t crackleSound;

    sfxHandle_t grenadeBounce1;
    sfxHandle_t grenadeBounce2;

    sfxHandle_t teamHealSound;
    sfxHandle_t teamRegenSound;

    sfxHandle_t teleInSound;
    sfxHandle_t teleOutSound;
    sfxHandle_t respawnSound;
    sfxHandle_t talkSound;
    sfxHandle_t landSound;
    sfxHandle_t fallSound;

    sfxHandle_t oneMinuteSound;
    sfxHandle_t fiveMinuteSound;

    sfxHandle_t threeFragSound;
    sfxHandle_t twoFragSound;
    sfxHandle_t oneFragSound;

#ifdef JK2AWARDS
    sfxHandle_t impressiveSound;
    sfxHandle_t excellentSound;
    sfxHandle_t deniedSound;
    sfxHandle_t humiliationSound;
    sfxHandle_t defendSound;
#endif

    /*
    sfxHandle_t takenLeadSound;
    sfxHandle_t tiedLeadSound;
    sfxHandle_t lostLeadSound;
    */

    sfxHandle_t rollSound;

    sfxHandle_t watrInSound;
    sfxHandle_t watrOutSound;
    sfxHandle_t watrUnSound;

    sfxHandle_t noforceSound;

    sfxHandle_t deploySeeker;
    sfxHandle_t medkitSound;

    // teamplay sounds
#ifdef JK2AWARDS
    sfxHandle_t captureAwardSound;
#endif
    sfxHandle_t redScoredSound;
    sfxHandle_t blueScoredSound;
    sfxHandle_t redLeadsSound;
    sfxHandle_t blueLeadsSound;
    sfxHandle_t teamsTiedSound;

    sfxHandle_t redFlagReturnedSound;
    sfxHandle_t blueFlagReturnedSound;
    sfxHandle_t redTookFlagSound;
    sfxHandle_t blueTookFlagSound;

    sfxHandle_t redYsalReturnedSound;
    sfxHandle_t blueYsalReturnedSound;
    sfxHandle_t redTookYsalSound;
    sfxHandle_t blueTookYsalSound;

    sfxHandle_t drainSound;

    // music blips
    sfxHandle_t happyMusic;
    sfxHandle_t dramaticFailure;

    // tournament sounds
    sfxHandle_t count3Sound;
    sfxHandle_t count2Sound;
    sfxHandle_t count1Sound;
    sfxHandle_t countFightSound;

    // new stuff
    qhandle_t patrolShader;
    qhandle_t assaultShader;
    qhandle_t campShader;
    qhandle_t followShader;
    qhandle_t defendShader;
    qhandle_t retrieveShader;
    qhandle_t escortShader;

    qhandle_t halfShieldModel;
    qhandle_t halfShieldShader;

    qhandle_t demp2Shell;
    qhandle_t demp2ShellShader;

    qhandle_t cursor;
    qhandle_t selectCursor;
    qhandle_t sizeCursor;

    // weapon icons
    EnumArray<qhandle_t, weapon_t, weapon_t::WP_NUM_WEAPONS> weaponIcons;
    EnumArray<qhandle_t, weapon_t, weapon_t::WP_NUM_WEAPONS> weaponIcons_NA;

    // holdable inventory item icons
    EnumArray<qhandle_t, holdable_t, holdable_t::HI_NUM_HOLDABLE> invenIcons;

    // force power icons
    EnumArray<qhandle_t, forcePowers_t, forcePowers_t::NUM_FORCE_POWERS> forcePowerIcons;

    qhandle_t rageRecShader;

    // other HUD parts
    int currentBackground;
    qhandle_t weaponIconBackground;
    qhandle_t forceIconBackground;
    qhandle_t inventoryIconBackground;

    sfxHandle_t holocronPickup;

    // Zoom
    sfxHandle_t zoomStart;
    sfxHandle_t zoomLoop;
    sfxHandle_t zoomEnd;
    sfxHandle_t disruptorZoomLoop;

    qhandle_t bdecal_bodyburn1;
    qhandle_t bdecal_saberglow;
    qhandle_t bdecal_burn1;
    qhandle_t mSaberDamageGlow;

    // For vehicles only now
    sfxHandle_t noAmmoSound;

} cgMedia_t;

// Stored FX handles
//--------------------
typedef struct cgEffects_s {
    // concussion
    fxHandle_t concussionShotEffect;
    fxHandle_t concussionImpactEffect;

    // BRYAR PISTOL
    fxHandle_t bryarShotEffect;
    fxHandle_t bryarPowerupShotEffect;
    fxHandle_t bryarWallImpactEffect;
    fxHandle_t bryarWallImpactEffect2;
    fxHandle_t bryarWallImpactEffect3;
    fxHandle_t bryarFleshImpactEffect;
    fxHandle_t bryarDroidImpactEffect;

    // BLASTER
    fxHandle_t blasterShotEffect;
    fxHandle_t blasterWallImpactEffect;
    fxHandle_t blasterFleshImpactEffect;
    fxHandle_t blasterDroidImpactEffect;

    // DISRUPTOR
    fxHandle_t disruptorRingsEffect;
    fxHandle_t disruptorProjectileEffect;
    fxHandle_t disruptorWallImpactEffect;
    fxHandle_t disruptorFleshImpactEffect;
    fxHandle_t disruptorAltMissEffect;
    fxHandle_t disruptorAltHitEffect;

    // BOWCASTER
    fxHandle_t bowcasterShotEffect;
    fxHandle_t bowcasterImpactEffect;

    // REPEATER
    fxHandle_t repeaterProjectileEffect;
    fxHandle_t repeaterAltProjectileEffect;
    fxHandle_t repeaterWallImpactEffect;
    fxHandle_t repeaterFleshImpactEffect;
    fxHandle_t repeaterAltWallImpactEffect;

    // DEMP2
    fxHandle_t demp2ProjectileEffect;
    fxHandle_t demp2WallImpactEffect;
    fxHandle_t demp2FleshImpactEffect;

    // FLECHETTE
    fxHandle_t flechetteShotEffect;
    fxHandle_t flechetteAltShotEffect;
    fxHandle_t flechetteWallImpactEffect;
    fxHandle_t flechetteFleshImpactEffect;

    // ROCKET
    fxHandle_t rocketShotEffect;
    fxHandle_t rocketExplosionEffect;

    // THERMAL
    fxHandle_t thermalExplosionEffect;
    fxHandle_t thermalShockwaveEffect;

    // TRIPMINE
    fxHandle_t tripmineLaserFX;
    fxHandle_t tripmineGlowFX;

    // FORCE
    fxHandle_t forceLightning;
    fxHandle_t forceLightningWide;

    fxHandle_t forceDrain;
    fxHandle_t forceDrainWide;
    fxHandle_t forceDrained;

    // TURRET
    fxHandle_t turretShotEffect;

    // Whatever
    fxHandle_t itemCone;

    fxHandle_t mSparks;
    fxHandle_t mSaberCut;
    fxHandle_t mTurretMuzzleFlash;
    fxHandle_t mSaberBlock;
    fxHandle_t mSaberBloodSparks;
    fxHandle_t mSaberBloodSparksSmall;
    fxHandle_t mSaberBloodSparksMid;
    fxHandle_t mSpawn;
    fxHandle_t mJediSpawn;
    fxHandle_t mBlasterDeflect;
    fxHandle_t mBlasterSmoke;
    fxHandle_t mForceConfustionOld;
    fxHandle_t mDisruptorDeathSmoke;
    fxHandle_t mSparkExplosion;
    fxHandle_t mTurretExplode;
    fxHandle_t mEmplacedExplode;
    fxHandle_t mEmplacedDeadSmoke;
    fxHandle_t mTripmineExplosion;
    fxHandle_t mDetpackExplosion;
    fxHandle_t mFlechetteAltBlow;
    fxHandle_t mStunBatonFleshImpact;
    fxHandle_t mAltDetonate;
    fxHandle_t mSparksExplodeNoSound;
    fxHandle_t mTripMineLaser;
    fxHandle_t mEmplacedMuzzleFlash;
    fxHandle_t mConcussionAltRing;
    fxHandle_t mHyperspaceStars;
    fxHandle_t mBlackSmoke;
    fxHandle_t mShipDestDestroyed;
    fxHandle_t mShipDestBurning;
    fxHandle_t mBobaJet;

    // footstep effects
    fxHandle_t footstepMud;
    fxHandle_t footstepSand;
    fxHandle_t footstepSnow;
    fxHandle_t footstepGravel;
    // landing effects
    fxHandle_t landingMud;
    fxHandle_t landingSand;
    fxHandle_t landingDirt;
    fxHandle_t landingSnow;
    fxHandle_t landingGravel;
    // splashes
    fxHandle_t waterSplash;
    fxHandle_t lavaSplash;
    fxHandle_t acidSplash;
} cgEffects_t;

inline constexpr int MAX_STATIC_MODELS = 4000;

typedef struct cg_staticmodel_s {
    qhandle_t model;
    vec3_t org;
    matrix3_t axes;
    float radius;
    float zoffset;
} cg_staticmodel_t;

// The client game static (cgs) structure hold everything
// loaded or calculated from the gamestate.  It will NOT
// be cleared when a tournament restart is done, allowing
// all clients to begin playing instantly
typedef struct cgs_s {
    gameState_t gameState; // gamestate from server
    glconfig_t glconfig;   // rendering configuration
    float screenXScale;    // derived from glconfig
    float screenYScale;
    float screenXBias;

    int serverCommandSequence; // reliable command stream counter
    int processedSnapshotNum;  // the number of snapshots cgame has requested

    bool localServer; // detected on startup by checking sv_running

    // parsed from serverinfo
    int siegeTeamSwitch;
    int showDuelHealths;
    gametype_t gametype;
    int debugMelee;
    int stepSlideFix;
    int noSpecMove;
    dmFlags_t dmflags;
    int fraglimit;
    int duel_fraglimit;
    int capturelimit;
    int timelimit;
    int maxclients;
    bool needpass;
    bool jediVmerc;
    int wDisable;
    int fDisable;

    char mapname[MAX_QPATH];
    char rawmapname[MAX_QPATH];
    //	char			redTeam[MAX_QPATH];
    //	char			blueTeam[MAX_QPATH];

    int voteTime;
    int voteYes;
    int voteNo;
    bool voteModified; // beep whenever changed
    char voteString[MAX_STRING_TOKENS];

    int teamVoteTime[2];
    int teamVoteYes[2];
    int teamVoteNo[2];
    bool teamVoteModified[2]; // beep whenever changed
    char teamVoteString[2][MAX_STRING_TOKENS];

    int levelStartTime;

    int scores1, scores2; // from configstrings
    int jediMaster;
    int duelWinner;
    int duelist1;
    int duelist2;
    int duelist3;
    // nmckenzie: DUEL_HEALTH.  hmm.
    int duelist1health;
    int duelist2health;
    int duelist3health;

    flagStatus_t redflag, blueflag; // flag status from configstrings
    flagStatus_t flagStatus;

    bool newHud;

    //
    // locally derived information from gamestate
    //
    qhandle_t gameModels[MAX_MODELS];
    sfxHandle_t gameSounds[MAX_SOUNDS];
    fxHandle_t gameEffects[MAX_FX];
    qhandle_t gameIcons[MAX_ICONS];

    int numInlineModels;
    qhandle_t inlineDrawModel[MAX_MODELS];
    vec3_t inlineModelMidpoints[MAX_MODELS];

    clientInfo_t clientinfo[MAX_CLIENTS];

    float cursorX;
    float cursorY;
    bool eventHandling;
    bool mouseCaptured;
    bool sizingHud;
    void* capturedItem;
    qhandle_t activeCursor;

    // media
    cgMedia_t media;

    // effects
    cgEffects_t effects;

    int numMiscStaticModels;
    cg_staticmodel_t miscStaticModels[MAX_STATIC_MODELS];

} cgs_t;

typedef struct siegeExtended_s {
    int health;
    int maxhealth;
    int ammo;
    std::optional<weapon_t> weapon = weapon_t::WP_NONE; // none when the ammo is not for the weapon held
    int lastUpdated;
} siegeExtended_t;

// keep an entry available for each client
extern siegeExtended_t cg_siegeExtendedData[MAX_CLIENTS];

//==============================================================================

extern cgs_t cgs;
extern cg_t cg;
extern centity_t cg_entities[MAX_GENTITIES];

extern centity_t* cg_permanents[MAX_GENTITIES];
extern int cg_numpermanents;

extern EnumArray<weaponInfo_t, weapon_t, MAX_WEAPONS> cg_weapons;
extern itemInfo_t cg_items[MAX_ITEMS];
extern markPoly_t cg_markPolys[MAX_MARK_POLYS];

// cg_cvar.cpp
#define XCVAR_PROTO
#include "cg_xcvar.h"
#undef XCVAR_PROTO
void CG_RegisterCvars(void);
void CG_UpdateCvars(void);

//
// cg_main.cpp
//
const char* CG_ConfigString(int index);
const char* CG_Argv(int arg);

void CG_StartMusic(bool bForceStart);

void CG_UpdateCvars(void);

int CG_CrosshairPlayer(void);
int CG_LastAttacker(void);
void CG_LoadMenus(const char* menuFile);
void CG_KeyEvent(fakeAscii_t key, bool down);
void CG_CharEvent(int character);
void CG_MouseEvent(float x, float y);
void CG_EventHandling(cgameEvent_t type);
void CG_RankRunFrame(void);
void CG_SetScoreSelection(void* menu);
void CG_BuildSpectatorString(void);
void CG_NextInventory_f(void);
void CG_PrevInventory_f(void);
void CG_NextForcePower_f(void);
void CG_PrevForcePower_f(void);

//
// cg_view.cpp
//
void CG_TestModel_f(void);
void CG_TestGun_f(void);
void CG_TestModelNextFrame_f(void);
void CG_TestModelPrevFrame_f(void);
void CG_TestModelNextSkin_f(void);
void CG_TestModelPrevSkin_f(void);
void CG_ZoomDown_f(void);
void CG_ZoomUp_f(void);
void CG_AddBufferedSound(sfxHandle_t sfx);

void CG_DrawActiveFrame(int serverTime, stereoFrame_t stereoView, bool demoPlayback);
/*
Ghoul2 Insert Start
*/

void CG_TestG2Model_f(void);
void CG_TestModelSurfaceOnOff_f(void);
void CG_ListModelSurfaces_f(void);
void CG_ListModelBones_f(void);
void CG_TestModelSetAnglespre_f(void);
void CG_TestModelSetAnglespost_f(void);
void CG_TestModelAnimate_f(void);
/*
Ghoul2 Insert End
*/

//
// cg_drawtools.cpp
//
void CG_FillRect(float x, float y, float width, float height, const float* color);
void CG_DrawPic(float x, float y, float width, float height, qhandle_t hShader);
void CG_DrawRotatePic(float x, float y, float width, float height, float angle, qhandle_t hShader);
void CG_DrawRotatePic2(float x, float y, float width, float height, float angle, qhandle_t hShader);
void CG_DrawString(float x, float y, const char* string, float charWidth, float charHeight, const float* modulate);

void CG_DrawNumField(int x, int y, int width, int value, int charWidth, int charHeight, numFont_t style, bool zeroFill);

void CG_DrawStringExt(int x, int y, const char* string, const float* setColor, bool forceColor, bool shadow, int charWidth, int charHeight, int maxChars);
void CG_DrawBigString(int x, int y, const char* s, float alpha);
void CG_DrawBigStringColor(int x, int y, const char* s, vec4_t color);
void CG_DrawSmallString(int x, int y, const char* s, float alpha);
void CG_DrawSmallStringColor(int x, int y, const char* s, vec4_t color);

int CG_DrawStrlen(const char* str);

float* CG_FadeColor(int startMsec, int totalMsec);
float* CG_TeamColor(team_t team);
void CG_TileClear(void);
void CG_ColorForHealth(vec4_t hcolor);
void CG_GetColorForHealth(int health, int armor, vec4_t hcolor);

void CG_DrawProportionalString(int x, int y, const char* str, textStyleFlags_t style, vec4_t color);
void CG_DrawScaledProportionalString(int x, int y, const char* str, textStyleFlags_t style, vec4_t color, float scale);
void CG_DrawRect(float x, float y, float width, float height, float size, const float* color);
void CG_DrawSides(float x, float y, float w, float h, float size);
void CG_DrawTopBottom(float x, float y, float w, float h, float size);

//
// cg_draw.cpp, cg_newDraw.cpp
//
extern int sortedTeamPlayers[TEAM_MAXOVERLAY];
extern int numSortedTeamPlayers;
extern char systemChat[256];

void CG_AddLagometerFrameInfo(void);
void CG_AddLagometerSnapshotInfo(snapshot_t* snap);
void CG_CenterPrint(const char* str, int y, int charWidth);
void CG_DrawHead(float x, float y, float w, float h, int clientNum, vec3_t headAngles);
void CG_DrawActive(stereoFrame_t stereoView);
void CG_DrawFlagModel(float x, float y, float w, float h, team_t team, bool force2D);
void CG_DrawTeamBackground(int x, int y, int w, int h, float alpha, team_t team);
void CG_OwnerDraw(float x, float y, float w, float h, float text_x, float text_y, int ownerDraw, int ownerDrawFlags, int align, float special, float scale,
                  vec4_t color, qhandle_t shader, int textStyle, menuFont_t font);
void CG_Text_Paint(float x, float y, float scale, vec4_t color, const char* text, float adjust, int limit, int style, menuFont_t iMenuFont);
int CG_Text_Width(const char* text, float scale, menuFont_t iMenuFont);
int CG_Text_Height(const char* text, float scale, menuFont_t iMenuFont);
float CG_GetValue(int ownerDraw);
bool CG_OwnerDrawVisible(int flags);
bool CG_RunMenuScript(const char** args);
bool CG_DeferMenuScript(const char** args);
void CG_ShowResponseHead(void);
void CG_GetTeamColor(vec4_t* color);
const char* CG_GetGameStatusText(void);
const char* CG_GetKillerText(void);
void CG_Draw3DModel(float x, float y, float w, float h, qhandle_t model, void* ghoul2, int g2radius, qhandle_t skin, vec3_t origin, vec3_t angles);
void CG_Text_PaintChar(float x, float y, float width, float height, float scale, float s, float t, float s2, float t2, qhandle_t hShader);
bool CG_YourTeamHasFlag(void);
bool CG_OtherTeamHasFlag(void);
qhandle_t CG_StatusHandle(teamtask_t task);

//
// cg_player.c
//
bool CG_RagDoll(centity_t* cent, vec3_t forcedAngles);
bool CG_G2TraceCollide(trace_t* tr, const vec3_t mins, const vec3_t maxs, const vec3_t lastValidStart, const vec3_t lastValidEnd);
// the Ghoul2 test of an entity's model as the client draws it, from start to end with a radius: the record in G2Trace[0]
void CG_G2TestModel(G2Trace_t& G2Trace, centity_t* cent, const vec3_t start, const vec3_t end, float radius);
void CG_AddGhoul2Mark(int shader, float size, vec3_t start, vec3_t end, int entnum, vec3_t entposition, float entangle, void* ghoul2, vec3_t scale,
                      int lifeTime);

void CG_CreateNPCClient(clientInfo_t** ci);
void CG_DestroyNPCClient(clientInfo_t** ci);

void CG_Player(centity_t* cent);
void CG_ResetPlayerEntity(centity_t* cent);
void CG_PlayerSwingAt(centity_t* cent, bgPlayerSwing_t* swing, entityState_t* state, int time);
void CG_AddRefEntityWithPowerups(refEntity_t* ent, entityState_t* state, team_t team);
void CG_NewClientInfo(int clientNum, bool entitiesInitialized);
sfxHandle_t CG_CustomSound(int clientNum, const char* soundName);
void CG_PlayerShieldHit(int entitynum, vec3_t angles, int amount);

//
// cg_predict.cpp
//
void CG_BuildSolidList(void);
contentsFlags_t CG_PointContents(const vec3_t point, int passEntityNum);
void CG_Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, contentsFlags_t mask);
void CG_G2Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int skipNumber, contentsFlags_t mask,
                g2TraceFlags_t flags);
void CG_PredictPlayerState(void);
void CG_PredictMiss_f(void);
void CG_PoseDrawn_f(void);
void CG_EntDrawn_f(void);
void CG_EntDrawnEvent(const centity_t* cent, entity_event_t event, const vec3_t position);
void CG_LoadDeferredPlayers(void);
void CG_ReceivePlayerState(centity_t* cent, entityState_t* state, int serverTime);
void CG_ExtrapolatePlayer(const playerExtrapState_t& newest, const playerExtrapState_t* previous, int time, int skipNumber, vec3_t origin, vec3_t angles);
void CG_ExtrapMiss_f(void);
void CG_ExtrapMissSnapshot(const snapshot_t* snap);

//
// cg_events.c
//
void CG_CheckEvents(centity_t* cent);
const char* CG_PlaceString(int rank);
void CG_EntityEvent(centity_t* cent, vec3_t position);
void CG_PainEvent(centity_t* cent, int health);
void CG_ReattachLimb(centity_t* source);

//
// cg_ents.cpp
//

void CG_S_AddLoopingSound(int entityNum, const vec3_t origin, sfxHandle_t sfx, sound::SoundClass soundClass);
void CG_S_AddRealLoopingSound(int entityNum, const vec3_t origin, sfxHandle_t sfx, sound::SoundClass soundClass);
void CG_S_StopLoopingSound(int entityNum, sfxHandle_t sfx);
void CG_S_UpdateLoopingSounds(int entityNum);

//
// cg_sound.cpp
//
// how fast an entity moves, for Doppler
void CG_EntitySoundVelocity(const centity_t* cent, vec3_t velocity);

void CG_SetEntitySoundPosition(centity_t* cent);
void CG_AddPacketEntities(bool isPortal);
void CG_ManualEntityRender(centity_t* cent);
void CG_Beam(centity_t* cent);

void CG_PositionEntityOnTag(refEntity_t* entity, const refEntity_t* parent, qhandle_t parentModel, const char* tagName);
void CG_PositionRotatedEntityOnTag(refEntity_t* entity, const refEntity_t* parent, qhandle_t parentModel, const char* tagName);

/*
Ghoul2 Insert Start
*/
void ScaleModelAxis(refEntity_t* ent);
/*
Ghoul2 Insert End
*/

//
// cg_turret.cpp
//
void TurretClientRun(centity_t* ent);

//
// cg_weapons.cpp
//
void CG_GetClientWeaponMuzzleBoltPoint(int clIndex, vec3_t to);

void CG_NextWeapon_f(void);
void CG_PrevWeapon_f(void);
void CG_Weapon_f(void);
void CG_WeaponClean_f(void);

void CG_RegisterWeapon(weapon_t weaponNum);
void CG_RegisterItemVisuals(int itemNum);

void CG_FireWeapon(centity_t* cent, bool alt_fire);
void CG_MissileHitWall(weapon_t weapon, int clientNum, vec3_t origin, vec3_t dir, impactSound_t soundType, bool alt_fire, int charge);
void CG_MissileHitPlayer(weapon_t weapon, vec3_t origin, vec3_t dir, int entityNum, bool alt_fire);

void CG_AddViewWeapon(playerState_t* ps);
void CG_AddPlayerWeapon(refEntity_t* parent, playerState_t* ps, centity_t* cent, team_t team, vec3_t newAngles, bool thirdPerson);
void CG_DrawWeaponSelect(void);
void CG_DrawIconBackground(void);

void CG_OutOfAmmoChange(weapon_t oldWeapon); // should this be in pmove?

//
// cg_marks.cpp
//
void CG_InitMarkPolys(void);
void CG_AddMarks(void);
void CG_ImpactMark(qhandle_t markShader, const vec3_t origin, const vec3_t dir, float orientation, float r, float g, float b, float a, bool alphaFade,
                   float radius, bool temporary);

//
// cg_localents.cpp
//
void CG_InitLocalEntities(void);
localEntity_t* CG_AllocLocalEntity(void);
void CG_AddLocalEntities(void);

//
// cg_effects.cpp
//
localEntity_t* CG_SmokePuff(const vec3_t p, const vec3_t vel, float radius, float r, float g, float b, float a, float duration, int startTime, int fadeInTime,
                            leFlags_t leFlags, qhandle_t hShader);
void CG_BubbleTrail(vec3_t start, vec3_t end, float spacing);
void CG_GlassShatter(int entnum, vec3_t dmgPt, vec3_t dmgDir, float dmgRadius, int maxShards);
void CG_ScorePlum(int client, vec3_t org, int score);

void CG_Chunks(int owner, vec3_t origin, const vec3_t normal, const vec3_t mins, const vec3_t maxs, float speed, int numChunks, material_t chunkType,
               int customChunk, float baseScale);
void CG_MiscModelExplosion(vec3_t mins, vec3_t maxs, int size, material_t chunkType);

localEntity_t* CG_MakeExplosion(vec3_t origin, vec3_t dir, qhandle_t hModel, int numframes, qhandle_t shader, int msec, bool isSprite, float scale,
                                leFlags_t flags); // Overloaded in single player

void CG_SurfaceExplosion(vec3_t origin, vec3_t normal, float radius, float shake_speed, bool smoke);

void CG_TestLine(vec3_t start, vec3_t end, int time, unsigned int color, int radius);

void CG_InitGlass(void);

//
// cg_snapshot.cpp
//
void CG_ProcessSnapshots(void);

//
// cg_info.cpp
//
void CG_LoadingString(const char* s);
void CG_LoadingItem(int itemNum);
void CG_LoadingClient(int clientNum);
void CG_DrawInformation(void);

//
// cg_spawn.cpp
//
bool CG_SpawnString(const char* key, const char* defaultString, char** out);
// spawn string returns a temporary reference, you must CopyString() if you want to keep it
bool CG_SpawnFloat(const char* key, const char* defaultString, float* out);
bool CG_SpawnInt(const char* key, const char* defaultString, int* out);
bool CG_SpawnBoolean(const char* key, const char* defaultString, bool* out);
bool CG_SpawnVector(const char* key, const char* defaultString, float* out);
void CG_ParseEntitiesFromString(void);

//
// cg_scoreboard.cpp
//
bool CG_DrawOldScoreboard(void);
void CG_DrawOldTourneyScoreboard(void);

//
// cg_consolecmds.cpp
//
bool CG_ConsoleCommand(void);
void CG_InitConsoleCommands(void);

//
// cg_servercmds.cpp
//
void CG_ExecuteNewServerCommands(int latestSequence);
void CG_ParseServerinfo(void);
void CG_SetConfigValues(void);
void CG_ShaderStateChanged(void);

//
// cg_playerstate.cpp
//
int CG_IsMindTricked(int trickIndex1, int trickIndex2, int trickIndex3, int trickIndex4, int client);
void CG_Respawn(void);
void CG_TransitionPlayerState(playerState_t* ps, playerState_t* ops);
void CG_CheckChangedPredictableEvents(playerState_t* ps);

//
// cg_siege.c
//
void CG_InitSiegeMode(void);
void CG_SiegeRoundOver(centity_t* ent, team_t won);
void CG_SiegeObjectiveCompleted(centity_t* ent, team_t won, int objectivenum);

//===============================================

void BG_CycleInven(playerState_t* ps, int direction);
int BG_ProperForceIndex(forcePowers_t power);
void BG_CycleForce(playerState_t* ps, int direction);

const char* CG_GetStringEdString(const char* refSection, const char* refName);

void FX_TurretProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_TurretHitWall(vec3_t origin, vec3_t normal);
void FX_TurretHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_ConcussionHitWall(vec3_t origin, vec3_t normal);
void FX_ConcussionHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);
void FX_ConcussionProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_ConcAltShot(vec3_t start, vec3_t end);

//-----------------------------
// Effects related prototypes
//-----------------------------

// Environmental effects
void CG_Spark(vec3_t origin, vec3_t dir);

// Weapon prototypes
void FX_BryarHitWall(vec3_t origin, vec3_t normal);
void FX_BryarAltHitWall(vec3_t origin, vec3_t normal, int power);
void FX_BryarHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);
void FX_BryarAltHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_BlasterProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_BlasterAltFireThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_BlasterWeaponHitWall(vec3_t origin, vec3_t normal);
void FX_BlasterWeaponHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_ForceDrained(vec3_t origin, vec3_t dir);

//-----------------------------
// Effects related prototypes
//-----------------------------

// Environmental effects
void CG_Spark(vec3_t origin, vec3_t dir);

// Weapon prototypes
void FX_BryarHitWall(vec3_t origin, vec3_t normal);
void FX_BryarAltHitWall(vec3_t origin, vec3_t normal, int power);
void FX_BryarHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);
void FX_BryarAltHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_BlasterProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_BlasterAltFireThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_BlasterWeaponHitWall(vec3_t origin, vec3_t normal);
void FX_BlasterWeaponHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void CG_Init_CG(void);
void CG_Init_CGents(void);

void CG_SetGhoul2Info(refEntity_t* ent, centity_t* cent);
void CG_CreateBBRefEnts(entityState_t* s1, vec3_t origin);

void CG_InitG2Weapons(void);
void CG_ShutDownG2Weapons(void);
void CG_CopyG2WeaponInstance(centity_t* cent, weapon_t weaponNum, void* toGhoul2);
void* CG_G2WeaponInstance(centity_t* cent, weapon_t weapon);
void CG_CheckPlayerG2Weapons(playerState_t* ps, centity_t* cent);

void CG_SetSiegeTimerCvar(int msec);

void CG_ClearLightStyles(void);
void CG_RunLightStyles(void);
void CG_SetLightstyle(int i);

/*
Ghoul2 Insert End
*/

extern cgameImport_t* trap;
