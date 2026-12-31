///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "BossBeamVisual.h"
extern float RealRenderFPS;
#include "ZzzOpenglUtil.h"
#include "ZzzBMD.h"
#include "ZzzInfomation.h"
#include "ZzzObject.h"
#include "ZzzCharacter.h"
#include "ZzzLodTerrain.h"
#include "ZzzTexture.h"
#include "ZzzAi.h"
#include "ZzzEffect.h"
#include "DSPlaySound.h"
#include "WSClient.h"
#include "NewUISystem.h"


OBJECT Sprites[MAX_SPRITES];

namespace
{
	// Each search policy remembers the prefix it has already ruled out.
	int nextSpriteSlot[2] = {};
}

void ClearSprites()
{
	for (auto& sprite : Sprites)
		sprite.Live = false;
	nextSpriteSlot[0] = nextSpriteSlot[1] = 0;
}

int CreateSprite(int Type, vec3_t Position, float Scale, vec3_t Light, OBJECT* Owner, float Rotation, int SubType)
{
    // The old FPS cliff rejected every non-local owner, including bosses and
    // their skill objects. Restrict that decoration rule to actual remote players.
    const bool remotePlayer=Owner && Hero && Owner!=&Hero->Object &&
        Owner->Kind==KIND_PLAYER && Owner->Type==MODEL_PLAYER;
    if(BossBeamVisual::SuppressRemoteDecoration(remotePlayer,Type==BITMAP_FORMATION_MARK,RealRenderFPS))return false;

	const bool restrictSlots = RealRenderFPS > 0.0f && RealRenderFPS < 50.0f;
	int& firstCandidate = nextSpriteSlot[restrictSlots ? 1 : 0];
	for (int i = firstCandidate; i < MAX_SPRITES; i++)
	{
		OBJECT* o = &Sprites[i];
		if (restrictSlots &&
			o->Type != BITMAP_FORMATION_MARK && (i & 1) != 0)
		{
			continue;
		}
		if (!o->Live)
		{
			o->Live = true;
			o->Type = Type;
			o->SubType = SubType;
			o->Owner = Owner;
			o->AnimationFrame = 1.f;
			o->Scale = Scale;
			o->Angle[2] = Rotation;
			VectorCopy(Position, o->Position);
			VectorCopy(Position, o->StartPosition);
			VectorCopy(Light, o->Light);
			firstCandidate = i + 1;
			return i;
		}
	}
	firstCandidate = MAX_SPRITES;
	return false;
}

void RenderSprite(OBJECT* o, OBJECT* Owner)
{
	if (o->Visible)
	{
		o->AnimationFrame += 0.1f;
		if (o->AnimationFrame > 1.f)
		{
			o->AnimationFrame = 1.f;
		}
	}
	else
	{
		o->AnimationFrame -= 0.1f;
		if (o->AnimationFrame < 0.2f)
		{
			o->AnimationFrame = 0.2f;
		}
	}

	float Scale = o->AnimationFrame * o->Scale;
	BITMAP_t* pBitmap = Bitmaps.GetTexture(o->Type);
	float Width = pBitmap->Width * Scale;
	float Height = pBitmap->Height * Scale;

	if (o->Type == BITMAP_FORMATION_MARK)
	{
		float u = 0.0f, v = 0.0f, uw, vw;
		uw = 0.33f; vw = 0.33f;
		switch (o->SubType)
		{
		case 0:
			u = 0.f; v = 0.f;
			break;

		case 1:
			u = 0.33f; v = 0.f;
			break;

		case 2:
			u = 0.66f; v = 0.f;
			break;

		case 3:
			u = 0.f; v = 0.33f;
			break;

		case 4:
			u = 0.33f; v = 0.33f;
			break;

		case 5:
			u = 0.66f; v = 0.33f;
			break;

		case 6:
			u = 0.f; v = 0.66f;
			break;

		case 7:
			u = 0.33f; v = 0.66f;
			break;
		}
		RenderSprite(o->Type, o->Position, 64, 64, o->Light, o->Angle[2], u, v, uw, vw);
	}
	else
	{
		RenderSprite(o->Type, o->Position, Width, Height, o->Light, o->Angle[2]);
	}
}

void RenderSprites(BYTE byRenderOneMore)
{
	if (g_pOption->GetRenderEffect() == false)
	{
		return;
	}
	nextSpriteSlot[0] = nextSpriteSlot[1] = 0;
	// Batch consecutive compatible glow sprites, preserving their order.
	// Texture/blend changes flush through the existing OpenGL state helpers.
	BeginSpriteArrayBatch();
	for (int i = 0; i < MAX_SPRITES; i++)
	{
		OBJECT* o = &Sprites[i];
		if (byRenderOneMore == 1)
		{
			if (o->Position[2] > 350.f)
			{
				continue;
			}
		}
		else if (byRenderOneMore == 2)
		{
			if (o->Position[2] <= 300.f)
			{
				o->Live = false;
				continue;
			}
		}

		if (o->Live)
		{
			if (o->Type == BITMAP_FORMATION_MARK)
			{
				EnableAlphaTest();
			}
			else if (o->SubType == 0)
			{
				EnableAlphaBlend();
			}
			else if (o->SubType == 1)
			{
				EnableAlphaBlendMinus();
			}
			else if (o->SubType == 2)
			{
				EnableAlphaTest();
			}
			else if (o->SubType == 3)
			{
				EnableAlphaBlend2();
			}
			RenderSprite(o, o->Owner);

			if (byRenderOneMore == 0 || byRenderOneMore == 2)
			{
				o->Live = false;
			}
		}
	}
	EndSpriteArrayBatch();
}

void CheckSprites()
{
	for (int i = 0; i < MAX_SPRITES; i++)
	{
		OBJECT* o = &Sprites[i];
		if (o->Live)
		{
			o->Visible = true;
		}
	}
}
