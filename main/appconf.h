// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// What frame/ needs to know of this app: names, and the sizes of its buffers.
#pragma once

#define APP_NAME    "Atari ST"
#define APP_MACHINE "ST"       // in the log
#define APP_FOLDER  "atarist"  // on the card
#define APP_SLUG    "com.annejan.atarist"

#define APP_SOUND_HZ 25033  // st.h's ST_AUDIO_HZ: app.c compares them

// A picture for the ST's screen: the widest and the highest one there is
// (medium resolution with its borders, high resolution)
#define PLAT_PIC_W 832
#define PLAT_PIC_H 400

// The files that the player can choose (disks.h)
#define DISKS_ENDINGS     "st msa stx"
#define DISKS_MSA         1  // unpack them
#define DISKS_NOT_ONE     "This is not an Atari ST disk"
#define DISKS_NONE_IN_ZIP "There is no .st, .msa or .stx disk in this zip"
