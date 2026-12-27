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

// cg_scoreboard -- draw the scoreboard on top of the game screen
#include "cg_local.h"
#include <ui/ui_shared.h>
#include <game/bg_saga.h>

constexpr int SCOREBOARD_X = 0;

constexpr int SB_HEADER = 86;
#define SB_TOP (SB_HEADER + 32)

// Where the status bar starts, so we don't overwrite it
constexpr int SB_STATUSBAR = 420;

constexpr int SB_NORMAL_HEIGHT = 25;
constexpr int SB_INTER_HEIGHT = 15; // interleaved height

constexpr int SB_MAXCLIENTS_NORMAL = (SB_STATUSBAR - SB_TOP) / SB_NORMAL_HEIGHT;
constexpr int SB_MAXCLIENTS_INTER = (SB_STATUSBAR - SB_TOP) / SB_INTER_HEIGHT - 1;

// Used when interleaved

// Normal
constexpr int SB_BOTICON_X = SCOREBOARD_X + 32;

constexpr int SB_SCORELINE_X = 100;
constexpr int SB_SCORELINE_WIDTH = 640 - SB_SCORELINE_X * 2;

constexpr int SB_RATING_WIDTH = 0; // (6 * BIGCHAR_WIDTH)
constexpr int SB_NAME_X = SB_SCORELINE_X;
constexpr double SB_SCORE_X = SB_SCORELINE_X + .55 * SB_SCORELINE_WIDTH;
constexpr double SB_PING_X = SB_SCORELINE_X + .70 * SB_SCORELINE_WIDTH;
constexpr double SB_TIME_X = SB_SCORELINE_X + .85 * SB_SCORELINE_WIDTH;

// The new and improved score board
//
// In cases where the number of clients is high, the score board heads are interleaved
// here's the layout

//
//	0   32   80  112  144   240  320  400   <-- pixel position
//  bot head bot head score ping time name
//
//  wins/losses are drawn on bot icon now

static bool localClient; // true if local client has been displayed

/*
=================
CG_DrawScoreboard
=================
*/
static void CG_DrawClientScore(int y, score_t* score, float* color, float fade, bool largeFormat)
{
    // vec3_t	headAngles;
    clientInfo_t* ci;
    int iconx = SB_BOTICON_X + (SB_RATING_WIDTH / 2);
    float scale = largeFormat ? 1.0f : 0.75f, iconSize = largeFormat ? SB_NORMAL_HEIGHT : SB_INTER_HEIGHT;

    if (score->client < 0 || score->client >= cgs.maxclients) {
        Q_PrintlnWarning("Bad score->client: {}", score->client);
        return;
    }

    ci = &cgs.clientinfo[score->client];

    // draw the handicap or bot skill marker (unless player has flag)
    if (ci->powerups & Bit(powerup_t::PW_NEUTRALFLAG)) {
        if (largeFormat)
            CG_DrawFlagModel(iconx, y - (32 - BIGCHAR_HEIGHT) / 2, iconSize, iconSize, team_t::TEAM_FREE, false);
        else
            CG_DrawFlagModel(iconx, y, iconSize, iconSize, team_t::TEAM_FREE, false);
    }

    else if (ci->powerups & Bit(powerup_t::PW_REDFLAG))
        CG_DrawFlagModel(iconx, y, iconSize, iconSize, team_t::TEAM_RED, false);

    else if (ci->powerups & Bit(powerup_t::PW_BLUEFLAG))
        CG_DrawFlagModel(iconx, y, iconSize, iconSize, team_t::TEAM_BLUE, false);

    else if (cgs.gametype == gametype_t::GT_POWERDUEL && (ci->duelTeam == duelTeam_t::DUELTEAM_LONE || ci->duelTeam == duelTeam_t::DUELTEAM_DOUBLE)) {
        CG_DrawPic(iconx, y, iconSize, iconSize,
                   trap->R_RegisterShaderNoMip((ci->duelTeam == duelTeam_t::DUELTEAM_LONE) ? "gfx/mp/pduel_icon_lone" : "gfx/mp/pduel_icon_double"));
    }

    else if (cgs.gametype == gametype_t::GT_SIEGE) { // try to draw the shader for this class on the scoreboard
        if (ci->siegeIndex != -1) {
            siegeClass_t* scl = &bgSiegeClasses[ci->siegeIndex];

            if (scl->classShader) {
                CG_DrawPic(iconx, y, largeFormat ? 24 : 12, largeFormat ? 24 : 12, scl->classShader);
            }
        }
    }

    // highlight your position
    if (score->client == cg.snap->ps.clientNum) {
        float hcolor[4];
        int rank;

        localClient = true;

        if (PS_Team(cg.snap->ps) == team_t::TEAM_SPECTATOR || cgs.gametype >= gametype_t::GT_TEAM) {
            rank = -1;
        }
        else {
            rank = cg.snap->ps.persistant[persEnum_t::PERS_RANK] & ~RANK_TIED_FLAG;
        }
        if (rank == 0) {
            hcolor[0] = 0;
            hcolor[1] = 0;
            hcolor[2] = 0.7f;
        }
        else if (rank == 1) {
            hcolor[0] = 0.7f;
            hcolor[1] = 0;
            hcolor[2] = 0;
        }
        else if (rank == 2) {
            hcolor[0] = 0.7f;
            hcolor[1] = 0.7f;
            hcolor[2] = 0;
        }
        else {
            hcolor[0] = 0.7f;
            hcolor[1] = 0.7f;
            hcolor[2] = 0.7f;
        }

        hcolor[3] = fade * 0.7;
        CG_FillRect(SB_SCORELINE_X - 5, y + 2, 640 - SB_SCORELINE_X * 2 + 10, largeFormat ? SB_NORMAL_HEIGHT : SB_INTER_HEIGHT, hcolor);
    }

    CG_Text_Paint(SB_NAME_X, y, 0.9f * scale, colorWhite, ci->name, 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);

    if (score->ping != -1) {
        if (ci->team != team_t::TEAM_SPECTATOR || cgs.gametype == gametype_t::GT_DUEL || cgs.gametype == gametype_t::GT_POWERDUEL) {
            if (cgs.gametype == gametype_t::GT_DUEL || cgs.gametype == gametype_t::GT_POWERDUEL) {
                CG_Text_Paint(SB_SCORE_X, y, 1.0f * scale, colorWhite, Q_Format("{}/{}", ci->wins, ci->losses).c_str(), 0, 0, ITEM_TEXTSTYLE_OUTLINED,
                              menuFont_t::FONT_SMALL);
            }
            else {
                CG_Text_Paint(SB_SCORE_X, y, 1.0f * scale, colorWhite, Q_Format("{}", score->score).c_str(), 0, 0, ITEM_TEXTSTYLE_OUTLINED,
                              menuFont_t::FONT_SMALL);
            }
        }

        if (cg_scoreboardBots.integer && ci->botSkill != -1)
            CG_Text_Paint(SB_PING_X, y, 1.0f * scale, colorWhite, "BOT", 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_SMALL);
        else
            CG_Text_Paint(SB_PING_X, y, 1.0f * scale, colorWhite, Q_Format("{}", score->ping).c_str(), 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_SMALL);
        CG_Text_Paint(SB_TIME_X, y, 1.0f * scale, colorWhite, Q_Format("{}", score->time).c_str(), 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_SMALL);
    }
    else {
        CG_Text_Paint(SB_SCORE_X, y, 1.0f * scale, colorWhite, "-", 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_SMALL);
        CG_Text_Paint(SB_PING_X, y, 1.0f * scale, colorWhite, "-", 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_SMALL);
        CG_Text_Paint(SB_TIME_X, y, 1.0f * scale, colorWhite, "-", 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_SMALL);
    }

    // add the "ready" marker for intermission exiting
    if (cg.snap->ps.stats[statIndex_t::STAT_CLIENTS_READY] & (1 << score->client)) {
        CG_Text_Paint(SB_NAME_X - 64, y + 2, 0.7f * scale, colorWhite, CG_GetStringEdString("MP_INGAME", "READY"), 0, 0, ITEM_TEXTSTYLE_OUTLINED,
                      menuFont_t::FONT_MEDIUM);
    }
}

/*
=================
CG_TeamScoreboard
=================
*/
static int CG_TeamScoreboard(int y, team_t team, float fade, int maxClients, int lineHeight, bool countOnly)
{
    int i;
    score_t* score;
    float color[4];
    int count;
    clientInfo_t* ci;

    color[0] = color[1] = color[2] = 1.0;
    color[3] = fade;

    count = 0;
    for (i = 0; i < cg.numScores && count < maxClients; i++) {
        score = &cg.scores[i];
        ci = &cgs.clientinfo[score->client];

        if (team != ci->team) {
            continue;
        }

        if (!countOnly) {
            CG_DrawClientScore(y + lineHeight * count, score, color, fade, lineHeight == SB_NORMAL_HEIGHT);
        }

        count++;
    }

    return count;
}

int CG_GetClassCount(team_t team, int siegeClass)
{
    int i = 0;
    int count = 0;
    clientInfo_t* ci;
    siegeClass_t* scl;

    for (i = 0; i < cgs.maxclients; i++) {
        ci = &cgs.clientinfo[i];

        if ((!ci->infoValid) || (team != ci->team)) {
            continue;
        }

        scl = &bgSiegeClasses[ci->siegeIndex];

        // Correct class?
        if (siegeClass != scl->classShader) {
            continue;
        }

        count++;
    }

    return count;
}

int CG_GetTeamNonScoreCount(team_t team)
{
    int i = 0, count = 0;
    clientInfo_t* ci;

    for (i = 0; i < cgs.maxclients; i++) {
        ci = &cgs.clientinfo[i];

        if ((!ci->infoValid) || (team != ci->team && team != ci->siegeDesiredTeam)) {
            continue;
        }

        count++;
    }

    return count;
}

int CG_GetTeamCount(team_t team, int maxClients)
{
    int i = 0;
    int count = 0;
    clientInfo_t* ci;
    score_t* score;

    for (i = 0; i < cg.numScores && count < maxClients; i++) {
        score = &cg.scores[i];
        ci = &cgs.clientinfo[score->client];

        if (team != ci->team) {
            continue;
        }

        count++;
    }

    return count;
}
/*
=================
CG_DrawScoreboard

Draw the normal in-game scoreboard
=================
*/
team_t cg_siegeWinTeam = team_t::TEAM_FREE;
bool CG_DrawOldScoreboard(void)
{
    int x, y, i, n1, n2;
    float fade;
    float* fadeColor;
    const char* s;
    formatText_t sText; // holds the text s points into
    int maxClients, realMaxClients;
    int lineHeight;
    int topBorderSize, bottomBorderSize;

    // don't draw amuthing if the menu or console is up
    if (cl_paused.integer) {
        cg.deferredPlayerLoading = 0;
        return false;
    }

    // don't draw scoreboard during death while warmup up
    if (cg.warmup && !cg.showScores) {
        return false;
    }

    if (cg.showScores || cg.predictedPlayerState.pm_type == pmtype_t::PM_DEAD || cg.predictedPlayerState.pm_type == pmtype_t::PM_INTERMISSION) {
        fade = 1.0;
        fadeColor = colorWhite;
    }
    else {
        fadeColor = CG_FadeColor(cg.scoreFadeTime, FADE_TIME);

        if (!fadeColor) {
            // next time scoreboard comes up, don't print killer
            cg.deferredPlayerLoading = 0;
            cg.killerName[0] = 0;
            return false;
        }
        fade = *fadeColor;
    }

    // fragged by ... line
    // or if in intermission and duel, prints the winner of the duel round
    if ((cgs.gametype == gametype_t::GT_DUEL || cgs.gametype == gametype_t::GT_POWERDUEL) && cgs.duelWinner != -1 &&
        cg.predictedPlayerState.pm_type == pmtype_t::PM_INTERMISSION) {
        s = (sText = Q_Format("{}^7 {}", cgs.clientinfo[cgs.duelWinner].name, CG_GetStringEdString("MP_INGAME", "DUEL_WINS"))).c_str();
        /*w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
        x = ( SCREEN_WIDTH - w ) / 2;
        y = 40;
        CG_DrawBigString( x, y, s, fade );
        */
        x = (SCREEN_WIDTH) / 2;
        y = 40;
        CG_Text_Paint(x - CG_Text_Width(s, 1.0f, menuFont_t::FONT_MEDIUM) / 2, y, 1.0f, colorWhite, s, 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    }
    else if ((cgs.gametype == gametype_t::GT_DUEL || cgs.gametype == gametype_t::GT_POWERDUEL) && cgs.duelist1 != -1 && cgs.duelist2 != -1 &&
             cg.predictedPlayerState.pm_type == pmtype_t::PM_INTERMISSION) {
        if (cgs.gametype == gametype_t::GT_POWERDUEL && cgs.duelist3 != -1) {
            s = (sText = Q_Format("{}^7 {} {}^7 {} {}", cgs.clientinfo[cgs.duelist1].name, CG_GetStringEdString("MP_INGAME", "SPECHUD_VERSUS"),
                                  cgs.clientinfo[cgs.duelist2].name, CG_GetStringEdString("MP_INGAME", "AND"), cgs.clientinfo[cgs.duelist3].name))
                    .c_str();
        }
        else {
            s = (sText = Q_Format("{}^7 {} {}", cgs.clientinfo[cgs.duelist1].name, CG_GetStringEdString("MP_INGAME", "SPECHUD_VERSUS"),
                                  cgs.clientinfo[cgs.duelist2].name))
                    .c_str();
        }
        /*w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
        x = ( SCREEN_WIDTH - w ) / 2;
        y = 40;
        CG_DrawBigString( x, y, s, fade );
        */
        x = (SCREEN_WIDTH) / 2;
        y = 40;
        CG_Text_Paint(x - CG_Text_Width(s, 1.0f, menuFont_t::FONT_MEDIUM) / 2, y, 1.0f, colorWhite, s, 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    }
    else if (cg.killerName[0]) {
        s = (sText = Q_Format("{} {}", CG_GetStringEdString("MP_INGAME", "KILLEDBY"), cg.killerName)).c_str();
        /*w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
        x = ( SCREEN_WIDTH - w ) / 2;
        y = 40;
        CG_DrawBigString( x, y, s, fade );
        */
        x = (SCREEN_WIDTH) / 2;
        y = 40;
        CG_Text_Paint(x - CG_Text_Width(s, 1.0f, menuFont_t::FONT_MEDIUM) / 2, y, 1.0f, colorWhite, s, 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    }

    // current rank
    if (cgs.gametype == gametype_t::GT_POWERDUEL) { // do nothing?
    }
    else if (cgs.gametype < gametype_t::GT_TEAM) {
        if (PS_Team(cg.snap->ps) != team_t::TEAM_SPECTATOR) {
            char sPlace[256];
            char sOf[256];
            char sWith[256];

            trap->SE_GetStringTextString("MP_INGAME_PLACE", sPlace, sizeof(sPlace));
            trap->SE_GetStringTextString("MP_INGAME_OF", sOf, sizeof(sOf));
            trap->SE_GetStringTextString("MP_INGAME_WITH", sWith, sizeof(sWith));

            s = (sText = Q_Format("{} {} ({} {}) {} {}", CG_PlaceString(cg.snap->ps.persistant[persEnum_t::PERS_RANK] + 1), sPlace, sOf, cg.numScores, sWith,
                                  cg.snap->ps.persistant[persEnum_t::PERS_SCORE]))
                    .c_str();
            //	w = CG_DrawStrlen( s ) * BIGCHAR_WIDTH;
            x = (SCREEN_WIDTH) / 2;
            y = 60;
            // CG_DrawBigString( x, y, s, fade );
            CG_DrawProportionalString(x, y, s, textStyleFlags_t::UI_CENTER | textStyleFlags_t::UI_DROPSHADOW, colorTable[ct_table_t::CT_WHITE]);
        }
    }
    else if (cgs.gametype != gametype_t::GT_SIEGE) {
        if (cg.teamScores[0] == cg.teamScores[1]) {
            s = (sText = Q_Format("{} {}", CG_GetStringEdString("MP_INGAME", "TIEDAT"), cg.teamScores[0])).c_str();
        }
        else if (cg.teamScores[0] >= cg.teamScores[1]) {
            s = (sText = Q_Format("{}, {} / {}", CG_GetStringEdString("MP_INGAME", "RED_LEADS"), cg.teamScores[0], cg.teamScores[1])).c_str();
        }
        else {
            s = (sText = Q_Format("{}, {} / {}", CG_GetStringEdString("MP_INGAME", "BLUE_LEADS"), cg.teamScores[1], cg.teamScores[0])).c_str();
        }

        x = (SCREEN_WIDTH) / 2;
        y = 60;

        CG_Text_Paint(x - CG_Text_Width(s, 1.0f, menuFont_t::FONT_MEDIUM) / 2, y, 1.0f, colorWhite, s, 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    }
    else if (cgs.gametype == gametype_t::GT_SIEGE && (cg_siegeWinTeam == SIEGETEAM_TEAM1 || cg_siegeWinTeam == SIEGETEAM_TEAM2)) {
        if (cg_siegeWinTeam == SIEGETEAM_TEAM1) {
            s = (sText = Q_Format("{}", CG_GetStringEdString("MP_INGAME", "SIEGETEAM1WIN"))).c_str();
        }
        else {
            s = (sText = Q_Format("{}", CG_GetStringEdString("MP_INGAME", "SIEGETEAM2WIN"))).c_str();
        }

        x = (SCREEN_WIDTH) / 2;
        y = 60;

        CG_Text_Paint(x - CG_Text_Width(s, 1.0f, menuFont_t::FONT_MEDIUM) / 2, y, 1.0f, colorWhite, s, 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    }

    // scoreboard
    y = SB_HEADER;

    CG_DrawPic(SB_SCORELINE_X - 40, y - 5, SB_SCORELINE_WIDTH + 80, 40, trap->R_RegisterShaderNoMip("gfx/menus/menu_buttonback.tga"));

    CG_Text_Paint(SB_NAME_X, y, 1.0f, colorWhite, CG_GetStringEdString("MP_INGAME", "NAME"), 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    if (cgs.gametype == gametype_t::GT_DUEL || cgs.gametype == gametype_t::GT_POWERDUEL) {
        char sWL[100];
        trap->SE_GetStringTextString("MP_INGAME_W_L", sWL, sizeof(sWL));

        CG_Text_Paint(SB_SCORE_X, y, 1.0f, colorWhite, sWL, 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    }
    else {
        CG_Text_Paint(SB_SCORE_X, y, 1.0f, colorWhite, CG_GetStringEdString("MP_INGAME", "SCORE"), 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    }
    CG_Text_Paint(SB_PING_X, y, 1.0f, colorWhite, CG_GetStringEdString("MP_INGAME", "PING"), 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);
    CG_Text_Paint(SB_TIME_X, y, 1.0f, colorWhite, CG_GetStringEdString("MP_INGAME", "TIME"), 0, 0, ITEM_TEXTSTYLE_OUTLINED, menuFont_t::FONT_MEDIUM);

    y = SB_TOP;

    // If there are more than SB_MAXCLIENTS_NORMAL, use the interleaved scores
    if (cg.numScores > SB_MAXCLIENTS_NORMAL) {
        maxClients = SB_MAXCLIENTS_INTER;
        lineHeight = SB_INTER_HEIGHT;
        topBorderSize = 8;
        bottomBorderSize = 16;
    }
    else {
        maxClients = SB_MAXCLIENTS_NORMAL;
        lineHeight = SB_NORMAL_HEIGHT;
        topBorderSize = 8;
        bottomBorderSize = 8;
    }
    realMaxClients = maxClients;

    localClient = false;

    // I guess this should end up being able to display 19 clients at once.
    // In a team game, if there are 9 or more clients on the team not in the lead,
    // we only want to show 10 of the clients on the team in the lead, so that we
    // have room to display the clients in the lead on the losing team.

    // I guess this can be accomplished simply by printing the first teams score with a maxClients
    // value passed in related to how many players are on both teams.
    if (cgs.gametype >= gametype_t::GT_TEAM) {
        //
        // teamplay scoreboard
        //
        y += lineHeight / 2;

        if (cg.teamScores[0] >= cg.teamScores[1]) {
            int team1MaxCl = CG_GetTeamCount(team_t::TEAM_RED, maxClients);
            int team2MaxCl = CG_GetTeamCount(team_t::TEAM_BLUE, maxClients);

            if (team1MaxCl > 10 && (team1MaxCl + team2MaxCl) > maxClients) {
                team1MaxCl -= team2MaxCl;
                // subtract as many as you have to down to 10, once we get there
                // we just set it to 10

                if (team1MaxCl < 10) {
                    team1MaxCl = 10;
                }
            }

            team2MaxCl = (maxClients - team1MaxCl); // team2 can display however many is left over after team1's display

            n1 = CG_TeamScoreboard(y, team_t::TEAM_RED, fade, team1MaxCl, lineHeight, true);
            CG_DrawTeamBackground(SB_SCORELINE_X - 5, y - topBorderSize, 640 - SB_SCORELINE_X * 2 + 10, n1 * lineHeight + bottomBorderSize, 0.33f,
                                  team_t::TEAM_RED);
            CG_TeamScoreboard(y, team_t::TEAM_RED, fade, team1MaxCl, lineHeight, false);
            y += (n1 * lineHeight) + BIGCHAR_HEIGHT;

            // maxClients -= n1;

            n2 = CG_TeamScoreboard(y, team_t::TEAM_BLUE, fade, team2MaxCl, lineHeight, true);
            CG_DrawTeamBackground(SB_SCORELINE_X - 5, y - topBorderSize, 640 - SB_SCORELINE_X * 2 + 10, n2 * lineHeight + bottomBorderSize, 0.33f,
                                  team_t::TEAM_BLUE);
            CG_TeamScoreboard(y, team_t::TEAM_BLUE, fade, team2MaxCl, lineHeight, false);
            y += (n2 * lineHeight) + BIGCHAR_HEIGHT;

            // maxClients -= n2;

            maxClients -= (team1MaxCl + team2MaxCl);
        }
        else {
            int team1MaxCl = CG_GetTeamCount(team_t::TEAM_BLUE, maxClients);
            int team2MaxCl = CG_GetTeamCount(team_t::TEAM_RED, maxClients);

            if (team1MaxCl > 10 && (team1MaxCl + team2MaxCl) > maxClients) {
                team1MaxCl -= team2MaxCl;
                // subtract as many as you have to down to 10, once we get there
                // we just set it to 10

                if (team1MaxCl < 10) {
                    team1MaxCl = 10;
                }
            }

            team2MaxCl = (maxClients - team1MaxCl); // team2 can display however many is left over after team1's display

            n1 = CG_TeamScoreboard(y, team_t::TEAM_BLUE, fade, team1MaxCl, lineHeight, true);
            CG_DrawTeamBackground(SB_SCORELINE_X - 5, y - topBorderSize, 640 - SB_SCORELINE_X * 2 + 10, n1 * lineHeight + bottomBorderSize, 0.33f,
                                  team_t::TEAM_BLUE);
            CG_TeamScoreboard(y, team_t::TEAM_BLUE, fade, team1MaxCl, lineHeight, false);
            y += (n1 * lineHeight) + BIGCHAR_HEIGHT;

            // maxClients -= n1;

            n2 = CG_TeamScoreboard(y, team_t::TEAM_RED, fade, team2MaxCl, lineHeight, true);
            CG_DrawTeamBackground(SB_SCORELINE_X - 5, y - topBorderSize, 640 - SB_SCORELINE_X * 2 + 10, n2 * lineHeight + bottomBorderSize, 0.33f,
                                  team_t::TEAM_RED);
            CG_TeamScoreboard(y, team_t::TEAM_RED, fade, team2MaxCl, lineHeight, false);
            y += (n2 * lineHeight) + BIGCHAR_HEIGHT;

            // maxClients -= n2;

            maxClients -= (team1MaxCl + team2MaxCl);
        }
        maxClients = realMaxClients;
        n1 = CG_TeamScoreboard(y, team_t::TEAM_SPECTATOR, fade, maxClients, lineHeight, false);
        y += (n1 * lineHeight) + BIGCHAR_HEIGHT;
    }
    else {
        //
        // free for all scoreboard
        //
        n1 = CG_TeamScoreboard(y, team_t::TEAM_FREE, fade, maxClients, lineHeight, false);
        y += (n1 * lineHeight) + BIGCHAR_HEIGHT;
        n2 = CG_TeamScoreboard(y, team_t::TEAM_SPECTATOR, fade, maxClients - n1, lineHeight, false);
        y += (n2 * lineHeight) + BIGCHAR_HEIGHT;
    }

    if (!localClient) {
        // draw local client at the bottom
        for (i = 0; i < cg.numScores; i++) {
            if (cg.scores[i].client == cg.snap->ps.clientNum) {
                CG_DrawClientScore(y, &cg.scores[i], fadeColor, fade, lineHeight == SB_NORMAL_HEIGHT);
                break;
            }
        }
    }

    // load any models that have been deferred
    if (++cg.deferredPlayerLoading > 10) {
        CG_LoadDeferredPlayers();
    }

    return true;
}

//================================================================================
