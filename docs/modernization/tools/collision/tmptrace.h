// Temporary, measurement only: the collision calls recorded and replayed (plan step 24 prototype). Not for the engine.
#pragma once

void TMP_RecBox(int kind, const trace_t* tr, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model,
                contentsFlags_t mask, int capsule, const vec3_t origin, const vec3_t angles);
void TMP_RecPC(int kind, contentsFlags_t result, const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles);
void TMP_RecTempBox(const vec3_t mins, const vec3_t maxs, int capsule);
void TMP_MapLoaded();
void TMP_MapCleared();
extern bool tmp_recording;
extern int tmp_walkMode;
void TMP_TraceWorldSwitch(trace_t* results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, contentsFlags_t brushmask, int capsule);
