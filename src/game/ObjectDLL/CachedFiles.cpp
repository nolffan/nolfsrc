// ----------------------------------------------------------------------- //
//
// MODULE  : CachedFiles.cpp
//
// PURPOSE : Pre load the following files for every level
//
// CREATED : 9/8/98
//
// (c) 1998-1999 Monolith Productions, Inc.  All Rights Reserved
//
// ----------------------------------------------------------------------- //

#include "stdafx.h"
#include "CachedFiles.h"

char* g_pCachedModels[] =
{
	"Props\\Models\\Goat1.abc",
    LTNULL,  // Make sure last element is null
};

char* g_pCachedTextures[] =
{
	"SFX\\Snow\\SprTex\\Snow1.dtx",
	"Props\\Skins\\Goat.dtx",
    LTNULL, // Make sure last element is null
};

char* g_pCachedSprite[] =
{
    LTNULL, // Make sure last element is null
};

char* g_pCachedSoundLocal[] =
{
	"Interface\\Snd\\bleedloop.wav",
	"Interface\\Snd\\poisonloop1.wav",
	"Interface\\Snd\\stunloop1.wav",
	"Interface\\Snd\\yawn0.wav",
	"Interface\\Snd\\sleeploop1.wav",
	"Interface\\Snd\\gasp1.wav",
	"Interface\\Snd\\gasp1.wav",
#ifndef NOLFSRC_MODERN
	// M-P5-29 (issue #88): no release has electro1.wav, with this spelling
	// of the folder or with "Interface". The modern build does not cache it.
	"Interfce\\Snd\\electro1.wav",
#endif
	LTNULL, // Make sure last element is null
};

char* g_pCachedSound3D[] =
{
    LTNULL, // Make sure last element is null
};

