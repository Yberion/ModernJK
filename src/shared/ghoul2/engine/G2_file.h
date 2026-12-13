/*
===========================================================================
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

// G2_file.h -- the models' files the renderers read from the disk, checked before their numbers are followed, the same
// in the three games' renderers: a Ghoul2 mesh or animation or an MD3 mesh checked whole (G2_CheckFile), a mesh's bones
// against its animation's (G2_CheckMeshBones); and the tables that rename a humanoid's bones from one game's skeleton
// into the other's, Jedi Outcast's 72 into Jedi Academy's 53 and back
#pragma once

#include <algorithm>

// a model's file read from the disk (G2_file.cpp): a Ghoul2 mesh or animation or an MD3 mesh checked whole, a file
// named .gla an animation; a refused one printed with why
[[nodiscard]] bool G2_CheckFile(const char* name, const void* buffer, long length);

// the bones a mesh's surfaces name (its numBones, or for a humanoid of the other game's skeleton the bones its renaming
// table names: G2_OLD_HUMANOID_BONES_NAMED, G2_NEW_HUMANOID_BONES_NAMED) against its animation's (G2_file.cpp): the
// same, as every mesh of the two games has them, else refused with why, by the loader named (a mesh made for another
// skeleton, or naming bones past its animation's)
[[nodiscard]] bool G2_CheckMeshBones(const char* loader, const char* name, int bonesNamed, int animationBones, const char* animName);

/*

Some information used in the creation of the JK2 - JKA bone remap table

These are the old bones:
Complete list of all 72 bones:

*/

inline constexpr int OldToNewRemapTable[72] = {
    0,  // Bone 0:   "model_root":           Parent: ""  (index -1)
    1,  // Bone 1:   "pelvis":               Parent: "model_root"  (index 0)
    2,  // Bone 2:   "Motion":               Parent: "pelvis"  (index 1)
    3,  // Bone 3:   "lfemurYZ":             Parent: "pelvis"  (index 1)
    4,  // Bone 4:   "lfemurX":              Parent: "pelvis"  (index 1)
    5,  // Bone 5:   "ltibia":               Parent: "pelvis"  (index 1)
    6,  // Bone 6:   "ltalus":               Parent: "pelvis"  (index 1)
    6,  // Bone 7:   "ltarsal":              Parent: "pelvis"  (index 1)
    7,  // Bone 8:   "rfemurYZ":             Parent: "pelvis"  (index 1)
    8,  // Bone 9:   "rfemurX":	            Parent: "pelvis"  (index 1)
    9,  // Bone10:   "rtibia":	            Parent: "pelvis"  (index 1)
    10, // Bone11:   "rtalus":	            Parent: "pelvis"  (index 1)
    10, // Bone12:   "rtarsal":              Parent: "pelvis"  (index 1)
    11, // Bone13:   "lower_lumbar":         Parent: "pelvis"  (index 1)
    12, // Bone14:   "upper_lumbar":	        Parent: "lower_lumbar"  (index 13)
    13, // Bone15:   "thoracic":	            Parent: "upper_lumbar"  (index 14)
    14, // Bone16:   "cervical":	            Parent: "thoracic"  (index 15)
    15, // Bone17:   "cranium":              Parent: "cervical"  (index 16)
    16, // Bone18:   "ceyebrow":	            Parent: "face_always_"  (index 71)
    17, // Bone19:   "jaw":                  Parent: "face_always_"  (index 71)
    18, // Bone20:   "lblip2":	            Parent: "face_always_"  (index 71)
    19, // Bone21:   "leye":		            Parent: "face_always_"  (index 71)
    20, // Bone22:   "rblip2":	            Parent: "face_always_"  (index 71)
    21, // Bone23:   "ltlip2":               Parent: "face_always_"  (index 71)
    22, // Bone24:   "rtlip2":	            Parent: "face_always_"  (index 71)
    23, // Bone25:   "reye":		            Parent: "face_always_"  (index 71)
    24, // Bone26:   "rclavical":            Parent: "thoracic"  (index 15)
    25, // Bone27:   "rhumerus":             Parent: "thoracic"  (index 15)
    26, // Bone28:   "rhumerusX":            Parent: "thoracic"  (index 15)
    27, // Bone29:   "rradius":              Parent: "thoracic"  (index 15)
    28, // Bone30:   "rradiusX":             Parent: "thoracic"  (index 15)
    29, // Bone31:   "rhand":                Parent: "thoracic"  (index 15)
    29, // Bone32:   "mc7":                  Parent: "thoracic"  (index 15)
    34, // Bone33:   "r_d5_j1":              Parent: "thoracic"  (index 15)
    35, // Bone34:   "r_d5_j2":              Parent: "thoracic"  (index 15)
    35, // Bone35:   "r_d5_j3":              Parent: "thoracic"  (index 15)
    30, // Bone36:   "r_d1_j1":              Parent: "thoracic"  (index 15)
    31, // Bone37:   "r_d1_j2":              Parent: "thoracic"  (index 15)
    31, // Bone38:   "r_d1_j3":              Parent: "thoracic"  (index 15)
    32, // Bone39:   "r_d2_j1":              Parent: "thoracic"  (index 15)
    33, // Bone40:   "r_d2_j2":              Parent: "thoracic"  (index 15)
    33, // Bone41:   "r_d2_j3":              Parent: "thoracic"  (index 15)
    32, // Bone42:   "r_d3_j1":			    Parent: "thoracic"  (index 15)
    33, // Bone43:   "r_d3_j2":		        Parent: "thoracic"  (index 15)
    33, // Bone44:   "r_d3_j3":              Parent: "thoracic"  (index 15)
    34, // Bone45:   "r_d4_j1":              Parent: "thoracic"  (index 15)
    35, // Bone46:   "r_d4_j2":	            Parent: "thoracic"  (index 15)
    35, // Bone47:   "r_d4_j3":		        Parent: "thoracic"  (index 15)
    36, // Bone48:   "rhang_tag_bone":	    Parent: "thoracic"  (index 15)
    37, // Bone49:   "lclavical":            Parent: "thoracic"  (index 15)
    38, // Bone50:   "lhumerus":	            Parent: "thoracic"  (index 15)
    39, // Bone51:   "lhumerusX":	        Parent: "thoracic"  (index 15)
    40, // Bone52:   "lradius":	            Parent: "thoracic"  (index 15)
    41, // Bone53:   "lradiusX":	            Parent: "thoracic"  (index 15)
    42, // Bone54:   "lhand":	            Parent: "thoracic"  (index 15)
    42, // Bone55:   "mc5":		            Parent: "thoracic"  (index 15)
    43, // Bone56:   "l_d5_j1":	            Parent: "thoracic"  (index 15)
    44, // Bone57:   "l_d5_j2":	            Parent: "thoracic"  (index 15)
    44, // Bone58:   "l_d5_j3":	            Parent: "thoracic"  (index 15)
    43, // Bone59:   "l_d4_j1":	            Parent: "thoracic"  (index 15)
    44, // Bone60:   "l_d4_j2":	            Parent: "thoracic"  (index 15)
    44, // Bone61:   "l_d4_j3":	            Parent: "thoracic"  (index 15)
    45, // Bone62:   "l_d3_j1":	            Parent: "thoracic"  (index 15)
    46, // Bone63:   "l_d3_j2":	            Parent: "thoracic"  (index 15)
    46, // Bone64:   "l_d3_j3":	            Parent: "thoracic"  (index 15)
    45, // Bone65:   "l_d2_j1":	            Parent: "thoracic"  (index 15)
    46, // Bone66:   "l_d2_j2":	            Parent: "thoracic"  (index 15)
    46, // Bone67:   "l_d2_j3":	            Parent: "thoracic"  (index 15)
    47, // Bone68:   "l_d1_j1":				Parent: "thoracic"  (index 15)
    48, // Bone69:   "l_d1_j2":	            Parent: "thoracic"  (index 15)
    48, // Bone70:   "l_d1_j3":				Parent: "thoracic"  (index 15)
    52  // Bone71:   "face_always_":			Parent: "cranium"  (index 17)
};

/*

Bone   0:   "model_root":
            Parent: ""  (index -1)
            #Kids:  1
            Child 0: (index 1), name "pelvis"

Bone   1:   "pelvis":
            Parent: "model_root"  (index 0)
            #Kids:  4
            Child 0: (index 2), name "Motion"
            Child 1: (index 3), name "lfemurYZ"
            Child 2: (index 7), name "rfemurYZ"
            Child 3: (index 11), name "lower_lumbar"

Bone   2:   "Motion":
            Parent: "pelvis"  (index 1)
            #Kids:  0

Bone   3:   "lfemurYZ":
            Parent: "pelvis"  (index 1)
            #Kids:  3
            Child 0: (index 4), name "lfemurX"
            Child 1: (index 5), name "ltibia"
            Child 2: (index 49), name "ltail"

Bone   4:   "lfemurX":
            Parent: "lfemurYZ"  (index 3)
            #Kids:  0

Bone   5:   "ltibia":
            Parent: "lfemurYZ"  (index 3)
            #Kids:  1
            Child 0: (index 6), name "ltalus"

Bone   6:   "ltalus":
            Parent: "ltibia"  (index 5)
            #Kids:  0

Bone   7:   "rfemurYZ":
            Parent: "pelvis"  (index 1)
            #Kids:  3
            Child 0: (index 8), name "rfemurX"
            Child 1: (index 9), name "rtibia"
            Child 2: (index 50), name "rtail"

Bone   8:   "rfemurX":
            Parent: "rfemurYZ"  (index 7)
            #Kids:  0

Bone   9:   "rtibia":
            Parent: "rfemurYZ"  (index 7)
            #Kids:  1
            Child 0: (index 10), name "rtalus"

Bone  10:   "rtalus":
            Parent: "rtibia"  (index 9)
            #Kids:  0

Bone  11:   "lower_lumbar":
            Parent: "pelvis"  (index 1)
            #Kids:  1
            Child 0: (index 12), name "upper_lumbar"

Bone  12:   "upper_lumbar":
            Parent: "lower_lumbar"  (index 11)
            #Kids:  1
            Child 0: (index 13), name "thoracic"

Bone  13:   "thoracic":
            Parent: "upper_lumbar"  (index 12)
            #Kids:  5
            Child 0: (index 14), name "cervical"
            Child 1: (index 24), name "rclavical"
            Child 2: (index 25), name "rhumerus"
            Child 3: (index 37), name "lclavical"
            Child 4: (index 38), name "lhumerus"

Bone  14:   "cervical":
            Parent: "thoracic"  (index 13)
            #Kids:  1
            Child 0: (index 15), name "cranium"

Bone  15:   "cranium":
            Parent: "cervical"  (index 14)
            #Kids:  1
            Child 0: (index 52), name "face_always_"

Bone  16:   "ceyebrow":
            Parent: "face_always_"  (index 52)
            #Kids:  0

Bone  17:   "jaw":
            Parent: "face_always_"  (index 52)
            #Kids:  0

Bone  18:   "lblip2":
            Parent: "face_always_"  (index 52)
            #Kids:  0

Bone  19:   "leye":
            Parent: "face_always_"  (index 52)
            #Kids:  0

Bone  20:   "rblip2":
            Parent: "face_always_"  (index 52)
            #Kids:  0

Bone  21:   "ltlip2":
            Parent: "face_always_"  (index 52)
            #Kids:  0

Bone  22:   "rtlip2":
            Parent: "face_always_"  (index 52)
            #Kids:  0

Bone  23:   "reye":
            Parent: "face_always_"  (index 52)
            #Kids:  0

Bone  24:   "rclavical":
            Parent: "thoracic"  (index 13)
            #Kids:  0

Bone  25:   "rhumerus":
            Parent: "thoracic"  (index 13)
            #Kids:  2
            Child 0: (index 26), name "rhumerusX"
            Child 1: (index 27), name "rradius"

Bone  26:   "rhumerusX":
            Parent: "rhumerus"  (index 25)
            #Kids:  0

Bone  27:   "rradius":
            Parent: "rhumerus"  (index 25)
            #Kids:  9
            Child 0: (index 28), name "rradiusX"
            Child 1: (index 29), name "rhand"
            Child 2: (index 30), name "r_d1_j1"
            Child 3: (index 31), name "r_d1_j2"
            Child 4: (index 32), name "r_d2_j1"
            Child 5: (index 33), name "r_d2_j2"
            Child 6: (index 34), name "r_d4_j1"
            Child 7: (index 35), name "r_d4_j2"
            Child 8: (index 36), name "rhang_tag_bone"

Bone  28:   "rradiusX":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  29:   "rhand":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  30:   "r_d1_j1":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  31:   "r_d1_j2":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  32:   "r_d2_j1":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  33:   "r_d2_j2":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  34:   "r_d4_j1":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  35:   "r_d4_j2":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  36:   "rhang_tag_bone":
            Parent: "rradius"  (index 27)
            #Kids:  0

Bone  37:   "lclavical":
            Parent: "thoracic"  (index 13)
            #Kids:  0

Bone  38:   "lhumerus":
            Parent: "thoracic"  (index 13)
            #Kids:  2
            Child 0: (index 39), name "lhumerusX"
            Child 1: (index 40), name "lradius"

Bone  39:   "lhumerusX":
            Parent: "lhumerus"  (index 38)
            #Kids:  0

Bone  40:   "lradius":
            Parent: "lhumerus"  (index 38)
            #Kids:  9
            Child 0: (index 41), name "lradiusX"
            Child 1: (index 42), name "lhand"
            Child 2: (index 43), name "l_d4_j1"
            Child 3: (index 44), name "l_d4_j2"
            Child 4: (index 45), name "l_d2_j1"
            Child 5: (index 46), name "l_d2_j2"
            Child 6: (index 47), name "l_d1_j1"
            Child 7: (index 48), name "l_d1_j2"
            Child 8: (index 51), name "lhang_tag_bone"

Bone  41:   "lradiusX":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  42:   "lhand":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  43:   "l_d4_j1":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  44:   "l_d4_j2":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  45:   "l_d2_j1":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  46:   "l_d2_j2":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  47:   "l_d1_j1":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  48:   "l_d1_j2":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  49:   "ltail":
            Parent: "lfemurYZ"  (index 3)
            #Kids:  0

Bone  50:   "rtail":
            Parent: "rfemurYZ"  (index 7)
            #Kids:  0

Bone  51:   "lhang_tag_bone":
            Parent: "lradius"  (index 40)
            #Kids:  0

Bone  52:   "face_always_":
            Parent: "cranium"  (index 15)
            #Kids:  8
            Child 0: (index 16), name "ceyebrow"
            Child 1: (index 17), name "jaw"
            Child 2: (index 18), name "lblip2"
            Child 3: (index 19), name "leye"
            Child 4: (index 20), name "rblip2"
            Child 5: (index 21), name "ltlip2"
            Child 6: (index 22), name "rtlip2"
            Child 7: (index 23), name "reye"



*/

// Jedi Academy's 53 bones renamed into Jedi Outcast's 72: a Jedi Academy humanoid's mesh in Jedi Outcast
inline constexpr int NewToOldRemapTable[53] = {
    0,  // JKA Bone 00 model_root           to JK2 Bone 00 model_root
    1,  // JKA Bone 01 pelvis               to JK2 Bone 01 pelvis
    2,  // JKA Bone 02 Motion               to JK2 Bone 02 Motion
    3,  // JKA Bone 03 lfemurYZ             to JK2 Bone 03 lfemurYZ
    4,  // JKA Bone 04 lfemurX              to JK2 Bone 04 lfemurX
    5,  // JKA Bone 05 ltibia               to JK2 Bone 05 ltibia
    6,  // JKA Bone 06 ltalus               to JK2 Bone 06 ltalus
    8,  // JKA Bone 07 rfemurYZ             to JK2 Bone 08 rfemurYZ
    9,  // JKA Bone 08 rfemurX              to JK2 Bone 09 rfemurX
    10, // JKA Bone 09 rtibia               to JK2 Bone 10 rtibia
    11, // JKA Bone 10 rtalus               to JK2 Bone 11 rtalus
    13, // JKA Bone 11 lower_lumbar         to JK2 Bone 13 lower_lumbar
    14, // JKA Bone 12 upper_lumbar         to JK2 Bone 14 upper_lumbar
    15, // JKA Bone 13 thoracic             to JK2 Bone 15 thoracic
    16, // JKA Bone 14 cervical             to JK2 Bone 16 cervical
    17, // JKA Bone 15 cranium              to JK2 Bone 17 cranium
    18, // JKA Bone 16 ceyebrow             to JK2 Bone 18 ceyebrow
    19, // JKA Bone 17 jaw                  to JK2 Bone 19 jaw
    20, // JKA Bone 18 lblip2               to JK2 Bone 20 lblip2
    21, // JKA Bone 19 leye                 to JK2 Bone 21 leye
    22, // JKA Bone 20 rblip2               to JK2 Bone 22 rblip2
    23, // JKA Bone 21 ltlip2               to JK2 Bone 23 ltlip2
    24, // JKA Bone 22 rtlip2               to JK2 Bone 24 rtlip2
    25, // JKA Bone 23 reye                 to JK2 Bone 25 reye
    26, // JKA Bone 24 rclavical            to JK2 Bone 26 rclavical
    27, // JKA Bone 25 rhumerus             to JK2 Bone 27 rhumerus
    28, // JKA Bone 26 rhumerusX            to JK2 Bone 28 rhumerusX
    29, // JKA Bone 27 rradius              to JK2 Bone 29 rradius
    30, // JKA Bone 28 rradiusX             to JK2 Bone 30 rradiusX
    31, // JKA Bone 29 rhand                to JK2 Bone 31 rhand
    36, // JKA Bone 30 r_d1_j1              to JK2 Bone 36 r_d1_j1
    37, // JKA Bone 31 r_d1_j2              to JK2 Bone 37 r_d1_j2
    39, // JKA Bone 32 r_d2_j1              to JK2 Bone 39 r_d2_j1
    40, // JKA Bone 33 r_d2_j2              to JK2 Bone 40 r_d2_j2
    45, // JKA Bone 34 r_d4_j1              to JK2 Bone 45 r_d4_j1
    46, // JKA Bone 35 r_d4_j2              to JK2 Bone 46 r_d4_j2
    48, // JKA Bone 36 rhang_tag_bone       to JK2 Bone 48 rhang_tag_bone
    49, // JKA Bone 37 lclavical            to JK2 Bone 49 lclavical
    50, // JKA Bone 38 lhumerus             to JK2 Bone 50 lhumerus
    51, // JKA Bone 39 lhumerusX            to JK2 Bone 51 lhumerusX
    52, // JKA Bone 40 lradius              to JK2 Bone 52 lradius
    53, // JKA Bone 41 lradiusX             to JK2 Bone 53 lradiusX
    54, // JKA Bone 42 lhand                to JK2 Bone 54 lhand
    59, // JKA Bone 43 l_d4_j1              to JK2 Bone 59 l_d4_j1
    60, // JKA Bone 44 l_d4_j2              to JK2 Bone 60 l_d4_j2
    65, // JKA Bone 45 l_d2_j1              to JK2 Bone 65 l_d2_j1
    66, // JKA Bone 46 l_d2_j2              to JK2 Bone 66 l_d2_j2
    68, // JKA Bone 47 l_d1_j1              to JK2 Bone 68 l_d1_j1
    69, // JKA Bone 48 l_d1_j2              to JK2 Bone 69 l_d1_j2
    3,  // JKA Bone 49 ltail                to JK2 Bone 03 lfemurYZ
    8,  // JKA Bone 50 rtail                to JK2 Bone 08 rfemurYZ
    54, // JKA Bone 51 lhang_tag_bone       to JK2 Bone 54 lhand
    71  // JKA Bone 52 face                 to JK2 Bone 71 face
};

// the bones a Jedi Outcast humanoid's mesh names once renamed into Jedi Academy's skeleton, and a Jedi Academy
// humanoid's into Jedi Outcast's
inline constexpr int G2_OLD_HUMANOID_BONES_NAMED = std::ranges::max(OldToNewRemapTable) + 1;
inline constexpr int G2_NEW_HUMANOID_BONES_NAMED = std::ranges::max(NewToOldRemapTable) + 1;
