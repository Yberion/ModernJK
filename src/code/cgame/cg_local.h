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

#ifndef __CG_LOCAL_H__
#define __CG_LOCAL_H__

#include <qcommon/q_shared.h>

// define GAME_INCLUDE so that g_public.h does not define the
// short, server-visible gclient_t and gentity_t structures,
// because we define the full size ones in this file
#define GAME_INCLUDE
#include <game/g_shared.h>
#include "cg_camera.h"
#include <shared/cgame/cg_sound.h>
#include <shared/qcommon/q_spine_correction.h>

// The entire cgame module is unloaded and reloaded on each level change,
// so there is NO persistant data between levels on the client side.
// If you absolutely need something stored, it can either be kept
// by the server in the server stored userinfos, or stashed in a cvar.

inline constexpr int FADE_TIME = 200;
inline constexpr int DAMAGE_DEFLECT_TIME = 100;
inline constexpr int DAMAGE_RETURN_TIME = 400;
inline constexpr int DAMAGE_TIME = 500;
inline constexpr int LAND_DEFLECT_TIME = 150;
inline constexpr int LAND_RETURN_TIME = 300;
inline constexpr int STEP_TIME = 200;
inline constexpr int DUCK_TIME = 100;
inline constexpr int WEAPON_SELECT_TIME = 1400;
// Zoom vars
inline constexpr float MAX_ZOOM_FOV = 3.0f;
inline constexpr float ZOOM_OUT_TIME = 100.0f;

inline constexpr int ITEM_BLOB_TIME = 200;
inline constexpr int FRAG_FADE_TIME = 1000; // time for fragments to fade away

inline constexpr int MAX_STEP_CHANGE = 32;

inline constexpr int MAX_VERTS_ON_POLY = 10;
inline constexpr int MAX_MARK_POLYS = 256;

inline constexpr int STAT_MINUS = 10; // num frame for '-' stats digit

inline constexpr int ICON_SIZE = 48;

// very large characters

inline constexpr int MAX_PRINTTEXT = 128;
inline constexpr int MAX_CAPTIONTEXT = 32; // we don't need 64 now since we don't use this for scroll text, and I needed to change a hardwired 128 to 256, so...

#include <shared/qcommon/q_gamesets.h>
#include <shared/qcommon/q_spsets.h>

inline constexpr int WAVE_AMPLITUDE = 1;
inline constexpr double WAVE_FREQUENCY = 0.4;

//=================================================

// player entities need to track more information
// than any other type of entity.

// note that not every player entity is a client entity,
// because corpses after respawn are outside the normal
// client numbering range

// when changing animation, set animationTime to frameTime + lerping time
// The current lerp will finish out, then it will lerp to the new animation
typedef struct {
    int oldFrame;
    int oldFrameTime; // time when ->oldFrame was exactly on

    int frame;
    int frameTime; // time when ->frame will be exactly on

    float backlerp;

    float yawAngle;
    bool yawing;
    float pitchAngle;
    bool pitching;

    animNumber_t animationNumber;
    animation_t* animation;
    int animationTime; // time when the first frame of the animation will be exact
} lerpFrame_t;

typedef struct {
    lerpFrame_t legs, torso;
    int painTime;
    int painDirection; // flip from 0 to 1

    // For persistent beam weapons, so they don't play their start sound more than once
    bool lightningFiring;

    // machinegun spinning
    //	float			barrelAngle;
    //	int				barrelTime;
    //	bool		barrelSpinning;
} playerEntity_t;

//=================================================

// centity_t have a direct corespondence with gentity_t in the game, but
// only the entityState_t is directly communicated to the cgame
struct centity_s {
    entityState_t currentState;     // from cg.frame
    const entityState_t* nextState; // from cg.nextFrame, if available
    bool interpolate;               // true if next is valid to interpolate to
    bool currentValid;              // true if cg.frame holds this entity

    int muzzleFlashTime; // move to playerEntity?
    bool altFire;        // move to playerEntity?

    int previousEvent;
    //	int				teleportFlag;

    //	int				trailTime;		// so missile trails can handle dropped initial packets
    int miscTime;

    playerEntity_t pe;
    SpineCorrectionAnims<animNumber_t> spineCorrection; // the spine's correction kept from one frame to the next (CG_G2ClientSpineAngles)
    SpineBlendSeen spineLegsBlend;                      // the last blends its legs' and torso's bones were given, as seen
    SpineBlendSeen spineTorsoBlend;

    //	int				errorTime;		// decay the error from this time
    //	vec3_t			errorOrigin;
    //	vec3_t			errorAngles;

    //	bool		extrapolated;	// false if origin / angles is an interpolation
    //	vec3_t			rawOrigin;
    //	vec3_t			rawAngles;

    //	vec3_t			beamEnd;

    // exact interpolated position of entity on this frame
    vec3_t lerpOrigin;
    vec3_t lerpAngles;
    vec3_t renderAngles; // for ET_PLAYERS, the actual angles it was rendered at- should be used by any getboltmatrix calls after CG_Player
    // the body's points as drawn, at cg.time from its drawn place, which its effects take; the game's own, which the
    // server's pose writes (code/game/g_pose.h), in its renderInfo and its sabers' blades
    renderInfo_t drawnInfo;
    vec3_t drawnBladePoint[MAX_SABERS][MAX_BLADES];
    vec3_t drawnBladeDir[MAX_SABERS][MAX_BLADES];
    float drawnBladeLength[MAX_SABERS][MAX_BLADES];

    float rotValue; // rotation increment for repeater effect

    int snapShotTime;

    // Pointer to corresponding gentity
    gentity_t* gent;
};

typedef centity_s centity_t;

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
    LE_FADE_MODEL,
    LE_FADE_SCALE_MODEL, // currently only for Demp2 shock sphere
    LE_FRAGMENT,
    LE_PUFF,
    LE_FADE_RGB,
    LE_LIGHT,
    LE_LINE,
    LE_QUAD,
    LE_SPRITE,
};

#include <shared/qcommon/q_clientflags.h>

enum class leBounceSound_t { LEBS_NONE, LEBS_METAL, LEBS_ROCK }; // fragment local entities can make sounds on impacts

typedef struct localEntity_s {
    struct localEntity_s *prev, *next;
    leType_t leType;
    leFlags_t leFlags;

    int startTime;
    int endTime;

    float lifeRate; // 1.0 / (endTime - startTime)

    trajectory_t pos;
    trajectory_t angles;

    float bounceFactor; // 0.0 = no bounce, 1.0 = perfect

    float color[4];

    float radius;

    float light;
    vec3_t lightColor;

    leBounceSound_t leBounceSoundType;

    refEntity_t refEntity;
    int ownerGentNum;
} localEntity_t;

//======================================================================

// each IT_* item has an associated itemInfo_t
// that constains media references necessary to present the
// item and its effects
typedef struct {
    bool registered;
    qhandle_t models;
    qhandle_t icon;
} itemInfo_t;

typedef struct {
    int itemNum;
} powerupInfo_t;

typedef struct {
    // NOTE: these probably get cleared in save/load!!!
    cgOverrideFlags_t active;     // bit-flag field of which overrides are active
    int thirdPersonEntity;        // who to center on
    float thirdPersonRange;       // how far to be from them
    float thirdPersonAngle;       // what angle to look at them from
    float thirdPersonVertOffset;  // how high to be above them
    float thirdPersonPitchOffset; // what offset pitch to apply the the camera view
    float thirdPersonCameraDamp;  // how tightly to move the camera pos behind the player
    float thirdPersonAlpha;       // how tightly to move the camera pos behind the player
    float fov;                    // what fov to use
    // NOTE: could put Alpha and HorzOffset and the target & camera damps, but no-one is trying to override those, so...
} overrides_t;

//======================================================================

// all cg.stepTime, cg.duckTime, cg.landTime, etc are set to cg.time when the action
// occurs, and they will have visible effects for #define STEP_TIME or whatever msec after

typedef struct {
    int clientFrame; // incremented each frame

    bool levelShot; // taking a level menu screenshot

    // there are only one or two snapshot_t that are relevent at a time
    int latestSnapshotNum;    // the number of snapshots the client system has received
    int latestSnapshotTime;   // the time from latestSnapshotNum, so we don't need to read the snapshot yet
    int processedSnapshotNum; // the number of snapshots cgame has requested
    snapshot_t* snap;         // cg.snap->serverTime <= cg.time
    snapshot_t* nextSnap;     // cg.nextSnap->serverTime > cg.time, or nullptr

    float frameInterpolation; // (float)( cg.time - cg.frame->serverTime ) / (cg.nextFrame->serverTime - cg.frame->serverTime)

    bool nextFrameTeleport;

    int frametime; // cg.time - cg.oldTime

    int time;    // this is the time value that the client
                 // is rendering at.
    int oldTime; // time at last frame, used for missile trails and prediction checking

    int timelimitWarnings; // 5 min, 1 min, overtime

    bool renderingThirdPerson; // during deaths, chasecams, etc
    // the body whose muzzle the last frame's view weapon wrote (its first person barrel, which its shots leave; the
    // server's pose leaves it), ENTITYNUM_NONE when none
    int viewWeaponMuzzle;

    // prediction state
    playerState_t predicted_player_state;
    bool validPPS; // clear until the first call to CG_PredictPlayerState

    float stepChange; // for stair up smoothing
    int stepTime;

    float duckChange; // for duck viewheight smoothing
    int duckTime;

    float landChange; // for landing hard
    int landTime;

    // input state sent to server
    weapon_t weaponSelect;
    saber_styles_t saberAnimLevelPending;

    // auto rotating items
    vec3_t autoAngles;
    vec3_t autoAxis[3];
    vec3_t autoAnglesFast;
    vec3_t autoAxisFast[3];

    // view rendering
    refdef_t refdef;
    vec3_t refdefViewAngles; // will be converted to refdef.viewaxis

    // zoom key
    int zoomMode; // 0 - not zoomed, 1 - binoculars, 2 - disruptor weapon
    int zoomDir;  // -1, 1
    int zoomTime;
    bool zoomLocked;

    // gonk use
    int batteryChargeTime;

    // FIXME:
    int forceCrosshairStartTime;
    int forceCrosshairEndTime;

    // information screen text during loading
    char infoScreenText[MAX_STRING_CHARS];

    // centerprinting
    int centerPrintTime;
    int centerPrintY;
    char centerPrint[1024];
    int centerPrintLines;

    // Scrolling text, caption text and LCARS text use this
    char printText[MAX_PRINTTEXT][128];
    int printTextY;

    char captionText[MAX_CAPTIONTEXT][256 /*128*/]; // bosted for taiwanese squealy radio static speech in kejim post
    int captionTextY;

    int scrollTextLines; // Number of lines being printed
    int scrollTextTime;

    int captionNextTextTime;
    int captionTextCurrentLine;
    int captionTextTime;
    int captionLetterTime;

    // For flashing health armor counter
    int oldhealth;
    int oldHealthTime;
    int oldarmor;
    int oldArmorTime;
    int oldammo;
    int oldAmmoTime;

    // low ammo warning state
    int lowAmmoWarning; // 1 = low, 2 = empty

    // crosshair client ID
    int crosshairClientNum;  // who you're looking at
    int crosshairClientTime; // last time you looked at them

    // powerup active flashing
    powerup_t powerupActive;
    int powerupTime;

    //==========================
    int creditsStart;

    itemNum_t itemPickup;
    int itemPickupTime;
    int itemPickupBlendTime; // the pulse around the crosshair is timed seperately

    float iconHUDPercent; // How far into opening sequence the icon HUD is
    int iconSelectTime;   // How long the Icon HUD has been active
    bool iconHUDActive;

    inventory_t DataPadInventorySelect; // Current inventory item chosen on Data Pad
    weapon_t DataPadWeaponSelect;       // Current weapon item chosen on Data Pad
    int DataPadforcepowerSelect;        // Current force power chosen on Data Pad

    bool messageLitActive; // Flag to show of message lite is active

    int weaponSelectTime;
    int weaponAnimation;
    int weaponAnimationTime;

    inventory_t inventorySelect; // Current inventory item chosen
    int inventorySelectTime;

    int forcepowerSelect; // Current force power chosen
    int forcepowerSelectTime;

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

    int loadLCARSStage;

    int missionInfoFlashTime;
    bool missionStatusShow;
    int missionStatusDeadTime;

    int forceHUDTotalFlashTime;
    int forceHUDNextFlashTime;
    bool forceHUDActive; // Flag to show force hud is off/on

    bool missionFailedScreen; // true if opened

    int weaponPickupTextTime;

    int VHUDFlashTime;
    bool VHUDTurboFlag;
    int HUDTickFlashTime;
    bool HUDArmorFlag;
    bool HUDHealthFlag;

    // view movement
    float v_dmg_time;
    float v_dmg_pitch;
    float v_dmg_roll;

    int wonkyTime; // when interrogator gets you, wonky time controls "drugged" camera view.

    vec3_t kick_angles; // weapon kicks
    int kick_time;      // when the kick happened, so it gets reduced over time

    // temp working variables for player view
    float bobfracsin;
    int bobcycle;
    float xyspeed;

    // development tool
    char testModelName[MAX_QPATH];
    /*
    Ghoul2 Insert Start
    */
    int testModel;
    // had to be moved so we wouldn't wipe these out with the memset - these have STL in them and shouldn't be cleared that way
    snapshot_t activeSnapshots[2];
    refEntity_t testModelEntity;
    /*
    Ghoul2 Insert End
    */
    overrides_t overrides; // for overriding certain third-person camera properties

} cg_t;

inline constexpr int MAX_SHOWPOWERS = 12;
extern forcePowers_t showPowers[MAX_SHOWPOWERS];
extern const char* showPowersName[MAX_SHOWPOWERS];
extern EnumArray<int, forcePowers_t, forcePowers_t::NUM_FORCE_POWERS> force_icons;
inline constexpr int MAX_DPSHOWPOWERS = 16;

//==============================================================================

typedef struct {
    int type;          // STRING or GRAPHIC
    float timer;       // When it changes
    int x;             // X position
    int y;             // Y positon
    int width;         // Graphic width
    int height;        // Graphic height
    char* file;        // File name of graphic/ text if STRING
    int ingameEnum;    // Index to ingame_text[]
    qhandle_t graphic; // Handle of graphic if GRAPHIC
    int min;           //
    int max;
    int target; // Final value
    int inc;
    int style;
    int color;     // Normal color
    void* pointer; // To an address
} screengraphics_s;

extern cg_t cg;
extern centity_t cg_entities[MAX_GENTITIES];

extern centity_t* cg_permanents[MAX_GENTITIES];
extern int cg_numpermanents;

extern EnumArray<weaponInfo_t, weapon_t, MAX_WEAPONS> cg_weapons;
extern EnumArray<itemInfo_t, itemNum_t, MAX_ITEMS> cg_items;
extern markPoly_t cg_markPolys[MAX_MARK_POLYS];

extern vmCvar_t cg_runpitch;
extern vmCvar_t cg_runroll;
extern vmCvar_t cg_bobup;
extern vmCvar_t cg_bobpitch;
extern vmCvar_t cg_bobroll;
extern vmCvar_t cg_shadows;
extern vmCvar_t cg_renderToTextureFX;
extern vmCvar_t cg_shadowCullDistance;
extern vmCvar_t cg_paused;
extern vmCvar_t cg_drawTimer;
extern vmCvar_t cg_drawFPS;
extern vmCvar_t cg_drawSnapshot;
extern vmCvar_t cg_drawAmmoWarning;
extern vmCvar_t cg_drawCrosshair;
extern vmCvar_t cg_dynamicCrosshair;
extern vmCvar_t cg_crosshairForceHint;
extern vmCvar_t cg_crosshairIdentifyTarget;
extern vmCvar_t cg_crosshairX;
extern vmCvar_t cg_crosshairY;
extern vmCvar_t cg_crosshairSize;
extern vmCvar_t cg_drawStatus;
extern vmCvar_t cg_drawHUD;
extern vmCvar_t cg_draw2D;
extern vmCvar_t cg_debugAnim;
#ifndef FINAL_BUILD
extern vmCvar_t cg_debugAnimTarget;
extern vmCvar_t cg_gun_frame;
#endif
extern vmCvar_t cg_gun_x;
extern vmCvar_t cg_gun_y;
extern vmCvar_t cg_gun_z;
extern vmCvar_t cg_debugSaber;
extern vmCvar_t cg_debugEvents;
extern vmCvar_t cg_footsteps;
extern vmCvar_t cg_addMarks;
extern vmCvar_t cg_drawGun;
extern vmCvar_t cg_autoswitch;
extern vmCvar_t cg_simpleItems;
extern vmCvar_t cg_fov;
extern vmCvar_t cg_fovAspectAdjust;
extern vmCvar_t cg_endcredits;
extern vmCvar_t cg_updatedDataPadForcePower1;
extern vmCvar_t cg_updatedDataPadForcePower2;
extern vmCvar_t cg_updatedDataPadForcePower3;
extern vmCvar_t cg_updatedDataPadObjective;
extern vmCvar_t cg_drawBreath;
extern vmCvar_t cg_roffdebug;
#ifndef FINAL_BUILD
extern vmCvar_t cg_roffval1;
extern vmCvar_t cg_roffval2;
extern vmCvar_t cg_roffval3;
extern vmCvar_t cg_roffval4;
#endif
extern vmCvar_t cg_thirdPerson;
extern vmCvar_t cg_thirdPersonRange;
extern vmCvar_t cg_thirdPersonMaxRange;
extern vmCvar_t cg_thirdPersonAngle;
extern vmCvar_t cg_thirdPersonPitchOffset;
extern vmCvar_t cg_thirdPersonVertOffset;
extern vmCvar_t cg_thirdPersonCameraDamp;
extern vmCvar_t cg_thirdPersonTargetDamp;
extern vmCvar_t cg_gunAutoFirst;

extern vmCvar_t cg_stereoSeparation;
extern vmCvar_t cg_developer;
extern vmCvar_t cg_timescale;
extern vmCvar_t cg_skippingcin;

extern vmCvar_t cg_pano;
extern vmCvar_t cg_panoNumShots;

extern vmCvar_t fx_freeze;
extern vmCvar_t fx_debug;

extern vmCvar_t cg_missionInfoFlashTime;
extern vmCvar_t cg_hudFiles;

extern vmCvar_t cg_turnAnims;
extern vmCvar_t cg_motionBoneComp;
extern vmCvar_t cg_reliableAnimSounds;

extern vmCvar_t cg_speedTrail;
extern vmCvar_t cg_fovViewmodel;
extern vmCvar_t cg_fovViewmodelAdjust;

extern vmCvar_t cg_scaleVehicleSensitivity;

void CG_NewClientinfo(int clientNum);
//
// cg_main.cpp
//
const char* CG_ConfigString(int index);
const char* CG_Argv(int arg);

void CG_StartMusic(bool bForceStart);

void CG_UpdateCvars(void);

int CG_CrosshairPlayer(void);
void CG_LoadMenus(const char* menuFile);

//
// cg_view.cpp
//
void CG_TestModel_f(void);
void CG_TestModelNextFrame_f(void);
void CG_TestModelPrevFrame_f(void);
void CG_TestModelNextSkin_f(void);
void CG_TestModelPrevSkin_f(void);

void CG_ZoomDown_f(void);
void CG_ZoomUp_f(void);

void CG_DrawActiveFrame(int serverTime, stereoFrame_t stereoView);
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

enum class textStyleFlags_t {
    CG_LEFT = 0x00000000, // default
    CG_CENTER = 0x00000001,
    CG_RIGHT = 0x00000002,
    CG_FORMATMASK = 0x00000007,
    CG_SMALLFONT = 0x00000010,
    CG_BIGFONT = 0x00000020, // default

    CG_DROPSHADOW = 0x00000800,
    CG_BLINK = 0x00001000,
    CG_INVERSE = 0x00002000,
    CG_PULSE = 0x00004000,
};
template <> inline constexpr bool enableEnumFlags<textStyleFlags_t> = true;

void CG_DrawRect(float x, float y, float width, float height, float size, const float* color);
void CG_FillRect(float x, float y, float width, float height, const float* color);
void CG_Scissor(float x, float y, float width, float height);
void CG_DrawPic(float x, float y, float width, float height, qhandle_t hShader);
void CG_DrawPic2(float x, float y, float width, float height, float s1, float t1, float s2, float t2, qhandle_t hShader);
void CG_DrawRotatePic(float x, float y, float width, float height, float angle, qhandle_t hShader);
void CG_DrawRotatePic2(float x, float y, float width, float height, float angle, qhandle_t hShader);
void CG_DrawString(float x, float y, const char* string, float charWidth, float charHeight, const float* modulate);
void CG_PrintInterfaceGraphics(int min, int max);
void CG_DrawNumField(int x, int y, int width, int value, int charWidth, int charHeight, numFont_t style, bool zeroFill);
void CG_DrawProportionalString(int x, int y, const char* str, textStyleFlags_t style, vec4_t color);

void CG_DrawStringExt(int x, int y, const char* string, const float* setColor, bool forceColor, bool shadow, int charWidth, int charHeight);
void CG_DrawSmallStringColor(int x, int y, const char* s, vec4_t color);

int CG_DrawStrlen(const char* str);

float* CG_FadeColor(int startMsec, int totalMsec);
void CG_TileClear(void);

//
// cg_draw.cpp
//
void CG_CenterPrint(const char* str, int y);
void CG_DrawActive(stereoFrame_t stereoView);
void CG_ScrollText(const char* str, int iPixelWidth);
void CG_CaptionText(const char* str, int sound);
void CG_CaptionTextStop(void);

//
// cg_text.c
//
void CG_DrawScrollText(void);
void CG_DrawCaptionText(void);
void CG_DrawCenterString(void);

//
// cg_player.c
//
void CG_AddGhoul2Mark(int type, float size, vec3_t hitloc, vec3_t hitdirection, int entnum, vec3_t entposition, float entangle, CGhoul2Info_v& ghoul2,
                      vec3_t modelScale, int lifeTime = 0, int firstModel = 0, vec3_t uaxis = 0);
void CG_Player(centity_t* cent);
void CG_ResetPlayerEntity(centity_t* cent);
// the pose's shared code (code/cgame/cg_pose.cpp) and this game's own parts of it (cg_players.cpp)
void CG_PoseDrawn(centity_t* cent, vec3_t legs[3], vec3_t angles);
void CG_BodyPoints(gentity_t* gent, const vec3_t origin, const vec3_t angles, const vec3_t viewAngles, int time, const vec3_t modelScale, bool bodyEyes,
                   renderInfo_t& out);
void CG_G2PlayerAngles(centity_t* cent, vec3_t legs[3], vec3_t angles);
bool CG_DrawnAnglesFlat(const gentity_t* gent);
orientations_t CG_EyeForwardAxis(const gentity_t* gent);
void CG_AddRefEntityWithPowerups(refEntity_t* ent, int powerups, centity_t* cent);
void CG_GetTagWorldPosition(refEntity_t* model, const char* tag, vec3_t pos, vec3_t axis[3]);

//
// cg_predict.cpp
//
contentsFlags_t CG_PointContents(const vec3_t point, int passEntityNum);
void CG_Trace(trace_t* result, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, const int skipNumber, const contentsFlags_t mask,
              const EG2_Collision eG2TraceType = EG2_Collision::G2_NOCOLLIDE);
void CG_PredictPlayerState(void);
// The player's missiles the game made that the drawn snapshot does not hold yet, added from the game's state.
void CG_AddPlayerMissiles();
// A missile whose flight the game changed ahead of the drawn world: its place along the flight as drawn.
bool CG_MissileFlightBeforeChange(const centity_t* cent, const gentity_t* ent, vec3_t out);
void CG_AddCEntity(centity_t* cent);
void CG_ResetEntity(centity_t* cent);
// the tree's own parts of cg_predict.cpp (code/cgame), in cg_ents.cpp and cg_view.cpp
int CG_AddPermanentSolids(centity_t** solids, int count);
bool CG_PlayerCarrierOffset(vec3_t offset);
bool CG_VehicleModifyUCmd(usercmd_t* cmd);
int CG_AnimationStartTime(const gentity_t* gent);

//
// cg_events.c
//
void CG_CheckEvents(centity_t* cent);
const char* CG_PlaceString(int rank);
void CG_EntityEvent(centity_t* cent, vec3_t position);

//
// cg_ents.cpp
//
vec3_t* CG_SetEntitySoundPosition(centity_t* cent);
void CG_AddPacketEntities(bool isPortal);
void CG_Beam(centity_t* cent, int color);
void CG_AdjustPositionForMover(const vec3_t in, int moverNum, int atTime, vec3_t out);

void CG_PositionEntityOnTag(refEntity_t* entity, const refEntity_t* parent, qhandle_t parentModel, const char* tagName);
void CG_PositionRotatedEntityOnTag(refEntity_t* entity, const refEntity_t* parent, qhandle_t parentModel, const char* tagName, orientation_t* tagOrient);

/*
Ghoul2 Insert Start
*/
void ScaleModelAxis(refEntity_t* ent);
/*
Ghoul2 Insert End
*/

//
// cg_weapons.cpp
//
void CG_NextWeapon_f(void);
void CG_PrevWeapon_f(void);
void CG_Weapon_f(void);
void CG_DPNextWeapon_f(void);
void CG_DPPrevWeapon_f(void);
void CG_DPNextInventory_f(void);
void CG_DPPrevInventory_f(void);
void CG_DPNextForcePower_f(void);
void CG_DPPrevForcePower_f(void);
int CG_DataPadUpdatedPowerSlot(void);

void CG_RegisterWeapon(weapon_t weaponNum);
void CG_RegisterItemVisuals(itemNum_t itemNum);
void CG_RegisterItemSounds(itemNum_t itemNum);

void CG_FireWeapon(centity_t* cent, bool alt_fire);

void CG_AddViewWeapon(playerState_t* ps);
void CG_DrawWeaponSelect(void);

void CG_OutOfAmmoChange(void); // should this be in pmove?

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

/*localEntity_t *CG_MakeExplosion( vec3_t origin, vec3_t dir,
                                qhandle_t hModel, int numframes, qhandle_t shader, int msec,
                                bool isSprite, float scale = 1.0f );// Overloaded

localEntity_t *CG_MakeExplosion( vec3_t origin, vec3_t dir,
                                qhandle_t hModel, int numframes, qhandle_t shader, int msec,
                                bool isSprite, float scale, int flags );// Overloaded
*/
localEntity_t* CG_AddTempLight(vec3_t origin, float scale, vec3_t color, int msec);

void CG_TestLine(vec3_t start, vec3_t end, int time, unsigned int color, int radius);

//
// cg_snapshot.cpp
//
void CG_ProcessSnapshots(void);

//
// cg_info.cpp
//
void CG_DrawInformation(void);

//
// cg_scoreboard.cpp
//
bool CG_DrawScoreboard(void);
extern void CG_MissionCompletion(void);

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

//
// cg_playerstate.cpp
//
void CG_Respawn(void);
void CG_TransitionPlayerState(playerState_t* ps, playerState_t* ops);

// cg_credits.cpp
//
void CG_Credits_Init(const char* psStripReference, vec4_t* pv4Color);
bool CG_Credits_Running(void);
bool CG_Credits_Draw(void);

//===============================================

//
// system calls
// These functions are how the cgame communicates with the main game system
//

// milliseconds should only be used for performance tuning, never
// for anything game related.  Get time from the CG_DrawActiveFrame parameter
int cgi_Milliseconds(void);

// console variable interaction
void cgi_Cvar_Register(vmCvar_t* vmCvar, const char* varName, const char* defaultValue, cvarFlags_t flags);
void cgi_Cvar_Update(vmCvar_t* vmCvar);
void cgi_Cvar_Set(const char* var_name, const char* value);

// ServerCommand and ConsoleCommand parameter access
int cgi_Argc(void);
void cgi_Argv(int n, char* buffer, int bufferLength);
void cgi_Args(char* buffer, int bufferLength);

// filesystem access
// returns length of file
int cgi_FS_FOpenFile(const char* qpath, fileHandle_t* f, fsMode_t mode);
int cgi_FS_Read(void* buffer, int len, fileHandle_t f);
int cgi_FS_Write(const void* buffer, int len, fileHandle_t f);
void cgi_FS_FCloseFile(fileHandle_t f);

// add commands to the local console as if they were typed in
// for map changing, etc.  The command is not executed immediately,
// but will be executed in order the next time console commands
// are processed
void cgi_SendConsoleCommand(const char* text);

// register a command name so the console can perform command completion.
// FIXME: replace this with a normal console command "defineCommand"?
void cgi_AddCommand(const char* cmdName);

// send a string to the server over the network
void cgi_SendClientCommand(const char* s);

// force a screen update, only used during gamestate load
void cgi_UpdateScreen(void);

// RMG
void cgi_RMG_Init(int terrainID, const char* terrainInfo);
int cgi_CM_RegisterTerrain(const char* terrainInfo);
void cgi_RE_InitRendererTerrain(const char* terrainInfo);

// model collision
void cgi_CM_LoadMap(const char* mapname, bool subBSP);
int cgi_CM_NumInlineModels(void);
clipHandle_t cgi_CM_InlineModel(int index); // 0 = world, 1+ = bmodels
// a box with the contents of the entity it stands for: what a point in it holds, what a trace hitting it reports, and
// which masks see it
clipHandle_t cgi_CM_TempBoxModel(const vec3_t mins, const vec3_t maxs, contentsFlags_t contents);
contentsFlags_t cgi_CM_PointContents(const vec3_t p, clipHandle_t model);
contentsFlags_t cgi_CM_TransformedPointContents(const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles);
void cgi_CM_BoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                     contentsFlags_t brushmask);
void cgi_CM_TransformedBoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                                contentsFlags_t brushmask, const vec3_t origin, const vec3_t angles);
// the same, for the merge of the entities' traces: the world's trace with the contents of everything the box starts in
// (none when nullptr), an entity's with what the trace tells besides trace_t
void cgi_CM_BoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                     contentsFlags_t brushmask, contentsFlags_t* startContents);
void cgi_CM_TransformedBoxTrace(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                                contentsFlags_t brushmask, const vec3_t origin, const vec3_t angles, traceDetails_t* details);

// Returns the projection of a polygon onto the solid brushes in the world
int cgi_CM_MarkFragments(int numPoints, const vec3_t* points, const vec3_t projection, int maxPoints, vec3_t pointBuffer, int maxFragments,
                         markFragment_t* fragmentBuffer);

//
// cg_sound.cpp
//
// how fast an entity moves, for Doppler
void CG_EntitySoundVelocity(const centity_t* cent, vec3_t velocity);

void cgi_R_LoadWorldMap(const char* mapname);

// all media should be registered during level startup to prevent
// hitches during gameplay
qhandle_t cgi_R_RegisterModel(const char* name); // returns rgb axis if not found
qhandle_t cgi_R_RegisterSkin(const char* name);
qhandle_t cgi_R_RegisterShader(const char* name);      // returns default shader if not found
qhandle_t cgi_R_RegisterShaderNoMip(const char* name); // returns all white if not found
qhandle_t cgi_R_RegisterFont(const char* name);
int cgi_R_Font_StrLenPixels(const char* text, const int iFontIndex, const float scale = 1.0f);
int cgi_R_Font_StrLenChars(const char* text);
int cgi_R_Font_HeightPixels(const int iFontIndex, const float scale = 1.0f);
void cgi_R_Font_DrawString(int ox, int oy, const char* text, const float* rgba, const int setIndex, int iMaxPixelWidth, const float scale = 1.0f);
bool cgi_Language_IsAsian(void);
bool cgi_Language_UsesSpaces(void);
unsigned cgi_AnyLanguage_ReadCharFromString(const char* psText, int* iAdvanceCount, bool* pbIsTrailingPunctuation = nullptr);

void cgi_R_SetRefractProp(float alpha, float stretch, bool prepost, bool negate);

// a scene is built up by calls to R_ClearScene and the various R_Add functions.
// Nothing is drawn until R_RenderScene is called.
void cgi_R_ClearScene(void);
// shakes the player's gamepad for a time in milliseconds: its heavy motor (low) and its light one (high), each from 0
// to 1; a shake asked while another lasts does not cut it
void cgi_Rumble(float low, float high, int milliseconds);
void cgi_R_AddRefEntityToScene(const refEntity_t* re);
void cgi_R_GetLighting(const vec3_t origin, vec3_t ambientLight, vec3_t directedLight, vec3_t ligthDir);

// used by miscents
bool cgi_R_inPVS(vec3_t p1, vec3_t p2);

// polys are intended for simple wall marks, not really for doing
// significant construction
void cgi_R_AddPolyToScene(qhandle_t hShader, int numVerts, const polyVert_t* verts);
void cgi_R_AddLightToScene(const vec3_t org, float intensity, float r, float g, float b);
void cgi_R_RenderScene(const refdef_t* fd);
void cgi_R_SetColor(const float* rgba); // nullptr = 1,1,1,1
void cgi_R_DrawStretchPic(float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader);

void cgi_R_ModelBounds(qhandle_t model, vec3_t mins, vec3_t maxs);
void cgi_R_LerpTag(orientation_t* tag, qhandle_t mod, int startFrame, int endFrame, float frac, const char* tagName);
// Does weird, barely controllable rotation behaviour
void cgi_R_DrawRotatePic(float x, float y, float w, float h, float s1, float t1, float s2, float t2, float a, qhandle_t hShader);
// rotates image around exact center point of passed in coords
void cgi_R_DrawRotatePic2(float x, float y, float w, float h, float s1, float t1, float s2, float t2, float a, qhandle_t hShader);
void cgi_R_SetRangeFog(float range);
void cgi_R_LAGoggles(void);
void cgi_R_Scissor(float x, float y, float w, float h);

// The glconfig_t, read at the start and again when the picture's size changed (CG_DISPLAY_CHANGED); the qhandle_t
// stay valid.
void cgi_GetGlconfig(glconfig_t* glconfig);

// the gamestate should be grabbed at startup, and whenever a
// configstring changes
void cgi_GetGameState(gameState_t* gamestate);

// cgame will poll each frame to see if a newer snapshot has arrived
// that it is interested in.  The time is returned seperately so that
// snapshot latency can be calculated.
void cgi_GetCurrentSnapshotNumber(int* snapshotNumber, int* serverTime);

// a snapshot get can fail if the snapshot (or the entties it holds) is so
// old that it has fallen out of the client system queue
bool cgi_GetSnapshot(int snapshotNumber, snapshot_t* snapshot);

bool cgi_GetDefaultState(int entityIndex, entityState_t* state);

// retrieve a text command from the server stream
// the current snapshot will hold the number of the most recent command
// false can be returned if the client system handled the command
// argc() / argv() can be used to examine the parameters of the command
bool cgi_GetServerCommand(int serverCommandNumber);

// returns the most recent command number that can be passed to GetUserCmd
// this will always be at least one higher than the number in the current
// snapshot, and it may be quite a few higher if it is a fast computer on
// a lagged connection
int cgi_GetCurrentCmdNumber(void);
bool cgi_GetUserCmd(int cmdNumber, usercmd_t* ucmd);

// used for the weapon select and zoom
void cgi_SetUserCmdValue(weapon_t stateValue, float sensitivityScale, float mPitchOverride, float mYawOverride);
void cgi_SetUserCmdAngles(float pitchOverride, float yawOverride, float rollOverride);

void CG_DrawMiscEnts(void);

//-----------------------------
// Effects related prototypes
//-----------------------------

// Weapon prototypes
void FX_Saber(vec3_t start, vec3_t normal, float height, float radius, saber_colors_t color);

void FX_BryarHitWall(vec3_t origin, vec3_t normal);
void FX_BryarAltHitWall(vec3_t origin, vec3_t normal, int power);
void FX_BryarHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);
void FX_BryarAltHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_BlasterProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_BlasterAltFireThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_BlasterWeaponHitWall(vec3_t origin, vec3_t normal);
void FX_BlasterWeaponHitPlayer(gentity_t* hit, vec3_t origin, vec3_t normal, bool humanoid);

void FX_DisruptorMainShot(vec3_t start, vec3_t end);
void FX_DisruptorAltShot(vec3_t start, vec3_t end, bool full);
void FX_DisruptorAltMiss(vec3_t origin, vec3_t normal);

void FX_BowcasterHitWall(vec3_t origin, vec3_t normal);
void FX_BowcasterHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_RepeaterHitWall(vec3_t origin, vec3_t normal);
void FX_RepeaterAltHitWall(vec3_t origin, vec3_t normal);
void FX_RepeaterHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);
void FX_RepeaterAltHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_DEMP2_HitWall(vec3_t origin, vec3_t normal);
void FX_DEMP2_HitPlayer(vec3_t origin, vec3_t normal, bool humanoid);
void FX_DEMP2_AltDetonate(vec3_t org, float size);

void FX_FlechetteProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_FlechetteWeaponHitWall(vec3_t origin, vec3_t normal);
void FX_FlechetteWeaponHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_RocketHitWall(vec3_t origin, vec3_t normal);
void FX_RocketHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);

void FX_ConcProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_ConcHitWall(vec3_t origin, vec3_t normal);
void FX_ConcHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);
void FX_ConcAltShot(vec3_t start, vec3_t end);
void FX_ConcAltMiss(vec3_t origin, vec3_t normal);

void FX_EmplacedHitWall(vec3_t origin, vec3_t normal, bool eweb);
void FX_EmplacedHitPlayer(vec3_t origin, vec3_t normal, bool eweb);
void FX_EmplacedProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);

void FX_ATSTMainHitWall(vec3_t origin, vec3_t normal);
void FX_ATSTMainHitPlayer(vec3_t origin, vec3_t normal, bool humanoid);
void FX_ATSTMainProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);

void FX_TuskenShotProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_TuskenShotWeaponHitWall(vec3_t origin, vec3_t normal);
void FX_TuskenShotWeaponHitPlayer(gentity_t* hit, vec3_t origin, vec3_t normal, bool humanoid);

void FX_NoghriShotProjectileThink(centity_t* cent, const struct weaponInfo_s* weapon);
void FX_NoghriShotWeaponHitWall(vec3_t origin, vec3_t normal);
void FX_NoghriShotWeaponHitPlayer(gentity_t* hit, vec3_t origin, vec3_t normal, bool humanoid);

void CG_BounceEffect(centity_t* cent, weapon_t weapon, vec3_t origin, vec3_t normal);
void CG_MissileStick(centity_t* cent, weapon_t weapon, vec3_t origin);

void CG_MissileHitPlayer(centity_t* cent, weapon_t weapon, vec3_t origin, vec3_t dir, bool altFire);
void CG_MissileHitWall(centity_t* cent, weapon_t weapon, vec3_t origin, vec3_t dir, bool altFire);

void CG_DrawTargetBeam(vec3_t start, vec3_t end, vec3_t norm, const char* beamFx, const char* impactFx);

bool CG_VehicleWeaponImpact(centity_t* cent);

/*
Ghoul2 Insert Start
*/
// CG specific API access
void trap_G2_SetGhoul2ModelIndexes(CGhoul2Info_v& ghoul2, qhandle_t* modelList, qhandle_t* skinList);
void CG_Init_CG(void);

void CG_SetGhoul2Info(refEntity_t* ent, centity_t* cent);

/*
Ghoul2 Insert End
*/
void trap_Com_SetOrgAngles(vec3_t org, vec3_t angles);
void trap_R_GetLightStyle(int style, color4ub_t color);
void trap_R_SetLightStyle(int style, int color);

int trap_CIN_PlayCinematic(const char* arg0, int xpos, int ypos, int width, int height, cinematicFlags_t bits, const char* psAudioFile = nullptr);
e_status trap_CIN_StopCinematic(int handle);
e_status trap_CIN_RunCinematic(int handle);
void trap_CIN_DrawCinematic(int handle);
void trap_CIN_SetExtents(int handle, int x, int y, int w, int h);
void* cgi_Z_Malloc(int size, memory::Tag tag);
void cgi_Z_Free(void* ptr);

int cgi_SP_GetStringTextString(const char* text, char* buf, int bufferlength);

void cgi_UI_Menu_Reset(void);
void cgi_UI_Menu_New(char* buf);
void cgi_UI_Menu_OpenByName(const char* buf);
void cgi_UI_SetActive_Menu(const char* name);
void cgi_UI_Parse_Int(int* value);
void cgi_UI_Parse_String(char* buf);
void cgi_UI_Parse_Float(float* value);
int cgi_UI_StartParseSession(const char* menuFile, char** buf);
void cgi_UI_ParseExt(const char** token);
void cgi_UI_MenuPaintAll(void);
void cgi_UI_MenuCloseAll(void);
void cgi_UI_String_Init(void);
int cgi_UI_GetMenuItemInfo(const char* menuFile, const char* itemName, int* x, int* y, int* w, int* h, vec4_t color, qhandle_t* background);
int cgi_UI_GetMenuInfo(const char* menuFile, int* x, int* y, int* w, int* h);
void cgi_UI_Menu_Paint(void* menu, bool force);
void* cgi_UI_GetMenuByName(const char* menu);

void SetWeaponSelectTime(void);

void CG_PlayEffectBolted(const char* fxName, const int modelIndex, const int boltIndex, const int entNum, vec3_t origin, int iLoopTime = 0,
                         const bool isRelative = false);
void CG_PlayEffectIDBolted(const int fxID, const int modelIndex, const int boltIndex, const int entNum, vec3_t origin, int iLoopTime = 0,
                           const bool isRelative = false);
void CG_PlayEffectOnEnt(const char* fxName, const int clientNum, vec3_t origin, const vec3_t fwd);
void CG_PlayEffectIDOnEnt(const int fxID, const int clientNum, vec3_t origin, const vec3_t fwd);
void CG_PlayEffect(const char* fxName, vec3_t origin, const vec3_t fwd);
void CG_PlayEffectID(const int fxID, vec3_t origin, const vec3_t fwd);

void CG_ClearLightStyles(void);
void CG_RunLightStyles(void);
void CG_SetLightstyle(int i);

int CG_MagicFontToReal(int menuFontIndex);

#endif //__CG_LOCAL_H__
