// Temporary, measurement only: the single player's collision calls recorded (plan step 24, part 4). Not for the engine.
#pragma once

void TMP_RecBox(int kind, const trace_t* tr, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                contentsFlags_t mask, const vec3_t origin, const vec3_t angles);
void TMP_RecPC(int kind, contentsFlags_t result, const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles);
void TMP_RecTempBox(const vec3_t mins, const vec3_t maxs);
void TMP_MapLoaded();
void TMP_MapCleared();
extern bool tmp_recording;
