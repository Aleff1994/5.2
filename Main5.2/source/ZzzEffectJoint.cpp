///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "WizardVisual.h"
#include "SkillEffectTextures.h"
#include "ParticleAllocationBurst.h"
#include "JointBatchTrial.h"
#include "JointTailHistory.h"
#include "SkillTrailTime.h"
#include "JointUpdateProfile.h"
#include "MapManager.h"
#include <chrono>
#include "MobileSpiritRender.h"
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
#include "CSPetSystem.h"
#include "GMBattleCastle.h"
#include "NewUISystem.h"


extern float g_fBoneSave[10][3][4];
extern float RealRenderFPS;

namespace
{
	// Preserva a ordem original dos joints e evita varrer a cauda vazia.
	int g_JointActiveEnd = 0;
	int g_JointSearchStart = 0;

	int GetAdaptiveJointRenderStride(int jointCount)
	{
		if (RealRenderFPS > 0.0f && RealRenderFPS < 35.0f)
		{
			if (jointCount > 350) return 4;
			if (jointCount > 200) return 3;
			if (jointCount > 100) return 2;
		}
		else if (RealRenderFPS > 0.0f && RealRenderFPS < 45.0f)
		{
			if (jointCount > 300) return 3;
			if (jointCount > 150) return 2;
		}
		else if (RealRenderFPS > 0.0f && RealRenderFPS < 55.0f && jointCount > 220)
		{
			return 2;
		}

		if (jointCount > 600)
			return 2;
		return 1;
	}

	bool IsProtectedCombatJoint(int type, int subtype)
	{
		return (type == MODEL_SPEARSKILL && subtype == 18) ||
			((type == BITMAP_JOINT_SPIRIT || type == BITMAP_JOINT_SPIRIT2) && subtype == 29) ||
			(type == BITMAP_JOINT_SPIRIT2 && subtype == 14);
	}

	bool IsRemoteTargetJoint(const JOINT* joint)
	{
		return joint != NULL && joint->Target != NULL &&
			(Hero == NULL || joint->Target != &Hero->Object);
	}
}

static constexpr float DeathStabJointLifetime = 30.f;
static constexpr float DeathStabFlightTime = 6.f;

static void UpdateDeathStabJoint(JOINT* joint)
{
	const float age = DeathStabJointLifetime - joint->LifeTime._runvalue;
	const float progress = fminf(1.f, fmaxf(0.f, age / DeathStabFlightTime));
	vec3_t path;
	VectorSubtract(joint->TargetPosition, joint->StartPosition, path);
	const float easedProgress = progress * (1.45f - .45f * progress);
	VectorMA(joint->StartPosition, easedProgress, path, joint->Position);
}

static void RenderDeathStabJoint(JOINT* joint)
{
	vec3_t path;
	VectorSubtract(joint->TargetPosition, joint->StartPosition, path);
	if (DotProduct(path, path) <= 1.f)
		return;

	vec3_t lateral = { -path[1], path[0], 0.f };
	const float lateralLength = sqrtf(DotProduct(lateral, lateral));
	if (lateralLength <= 1.f)
		return;
	VectorScale(lateral, 1.f / lateralLength, lateral);

	vec3_t view, billboard;
	VectorSubtract(CameraPosition, joint->Position, view);
	CrossProduct(path, view, billboard);
	const float billboardLength = sqrtf(DotProduct(billboard, billboard));
	if (billboardLength > 1.f)
		VectorScale(billboard, 1.f / billboardLength, billboard);
	else
		VectorCopy(lateral, billboard);

	const float age = DeathStabJointLifetime - joint->LifeTime._runvalue;
	const float fadeIn = fminf(1.f, .45f + age * .32f);
	const float fadeOut = fminf(1.f, fmaxf(0.f, joint->LifeTime._runvalue / 21.f));
	const float intensity = fadeIn * fadeOut * fadeOut * (3.f - 2.f * fadeOut);
	const float impact = fmaxf(0.f, 1.f - fabsf(age - DeathStabFlightTime) / 3.f);
	constexpr int sections = 20;
	struct Ribbon
	{
		float lateral;
		float height;
		float width;
		float red;
		float green;
		float blue;
	};
	static constexpr Ribbon ribbons[] = {
		{ -3.8f, +.80f, .18f, .22f, .37f, .67f },
		{ -2.5f, -.55f, .25f, .28f, .66f, .88f },
		{ -1.25f,+.35f, .22f, .40f, .59f, .88f },
		{  0.f,  -.20f, .33f, .48f, .85f, 1.f  },
		{ +1.3f, +.20f, .24f, .35f, .75f, .98f },
		{ +2.4f, -.70f, .20f, .32f, .47f, .82f },
		{ +3.6f, +.60f, .16f, .21f, .35f, .65f },
	};

	struct Vertex
	{
		vec3_t Point;
		float Light;
		float U;
	};
	EnableAlphaBlend();
	BindTexture(joint->TexType);
	glBegin(GL_TRIANGLES);
	for (const auto& ribbon : ribbons)
	{
		Vertex strip[sections + 1][3];
		for (int i = 0; i <= sections; ++i)
		{
			const float t = i / static_cast<float>(sections);
			// Each ribbon moves as one piece; it never grows out of a fixed point.
			vec3_t center;
			VectorMA(joint->Position, -.99f * t, path, center);
			const float sway = sinf(t * 5.7f + age * .23f + ribbon.lateral) * .23f;
			VectorMA(center, (ribbon.lateral + sway) * joint->Scale * t, lateral, center);
			center[2] += (ribbon.height + sway * .4f) * joint->Scale * t;

			const float fadeAtEnds = fminf(1.f, t * 19.f) * (1.f - t * t);
			const float nearTip = fmaxf(0.f, 1.f - 4.f * t);
			const float light = intensity * fadeAtEnds * (1.f + .44f * impact * nearTip);
			const float width = joint->Scale * ribbon.width * (.62f + .43f * t + .28f * impact * nearTip);
			for (int side = 0; side < 3; ++side)
			{
				Vertex& vertex = strip[i][side];
				VectorMA(center, (side - 1) * width, billboard, vertex.Point);
				vertex.Light = side == 1 ? light : 0.f;
				vertex.U = (21.f + t * 10.f) / 32.f;
			}
		}

		const auto emit = [&ribbon](const Vertex& vertex)
		{
			glColor3f(ribbon.red * vertex.Light, ribbon.green * vertex.Light, ribbon.blue * vertex.Light);
			glTexCoord2f(vertex.U, 16.5f / 32.f);
			glVertex3fv(vertex.Point);
		};
		for (int i = 0; i < sections; ++i)
		{
			for (int side = 0; side < 2; ++side)
			{
				emit(strip[i][side]);
				emit(strip[i][side + 1]);
				emit(strip[i + 1][side]);
				emit(strip[i][side + 1]);
				emit(strip[i + 1][side + 1]);
				emit(strip[i + 1][side]);
			}
		}
	}
	glEnd();
}

void CreateJointSync(int Type, vec3_t Position, vec3_t TargetPosition, vec3_t Angle, int SubType, OBJECT* Target, float Scale, short PK, WORD SkillIndex, WORD SkillSerialNum, int iChaIndex, const float* vColor, short int sTargetIndex)
{
	if (checkNormalizer)
	{
		CreateJoint(Type, Position, TargetPosition, Angle, SubType, Target, Scale, PK, SkillIndex, SkillSerialNum, iChaIndex, vColor, sTargetIndex);
	}
}

void CreateJointFpsChecked(int Type, vec3_t Position, vec3_t TargetPosition, vec3_t Angle, int SubType, OBJECT* Target, float Scale, short PKKey, WORD SkillIndex, WORD SkillSerialNum, int iChaIndex, const float* vPriorColor, short int sTargetindex)
{
	static unsigned int s_CreateCounter = 0;
	if (IsProtectedCombatJoint(Type, SubType) || (Hero != NULL && Target == &Hero->Object))
	{
		CreateJoint(Type, Position, TargetPosition, Angle, SubType, Target, Scale, PKKey, SkillIndex, SkillSerialNum, iChaIndex, vPriorColor, sTargetindex);
		return;
	}
	int stride = 1;
	if (RealRenderFPS > 0.0f && RealRenderFPS < 30.0f) stride = 4;
	else if (RealRenderFPS > 0.0f && RealRenderFPS < 40.0f) stride = 3;
	else if (RealRenderFPS > 0.0f && RealRenderFPS < 50.0f) stride = 2;
	if (stride > 1 && ((s_CreateCounter++) % stride) != 0)
		return;
	CreateJoint(Type, Position, TargetPosition, Angle, SubType, Target, Scale, PKKey, SkillIndex, SkillSerialNum, iChaIndex, vPriorColor, sTargetindex);
}

static bool HasTimedRibbon(const JOINT* o)
{
	return (o->Type == BITMAP_JOINT_SPIRIT && o->SubType == MOBILE_EVIL_SPIRIT_SUBTYPE) ||
		(o->Type == MODEL_SPEARSKILL && o->SubType == 0);
}

static SkillTrailTime::History s_Ribbons[MAX_JOINTS];

void CreateJoint(int Type, vec3_t Position, vec3_t TargetPosition, vec3_t Angle, int SubType, OBJECT* Target, float Scale, short PKKey, WORD SkillIndex, WORD SkillSerialNum, int iChaIndex, const float* vPriorColor, short int sTargetindex)
{
    const auto searchStart = JointUpdateProfile::Get().active
        ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
	// Preserve circular first-free order without a remainder per occupied slot.
	for (int scan = 0, i = g_JointSearchStart; scan < MAX_JOINTS;
		++scan, i = (i + 1 == MAX_JOINTS ? 0 : i + 1))
	{
		JOINT* o = &Joints[i];
		if (!o->Live)
		{
			JointUpdateProfile::Allocation(static_cast<unsigned>(scan + 1), true, searchStart);
			o->Live = true;
			o->Type = Type;
			o->TexType = o->Type;
			o->SubType = SubType;
			o->RenderType = RENDER_TYPE_ALPHA_BLEND;
			o->RenderFace = RENDER_FACE_ONE | RENDER_FACE_TWO;
			o->Collision = false;
			o->PKKey = PKKey;
			o->Skill = SkillIndex;
			o->Velocity = 0.f;
			o->Target = NULL;
			o->m_bCreateTails = true;
			o->byOnlyOneRender = 0;
			o->bTileMapping = false;
			o->m_byReverseUV = 0;
			o->m_bySkillSerialNum = (BYTE)SkillSerialNum;
			o->m_sTargetIndex = sTargetindex;
			VectorCopy(Position, o->Position);
			VectorCopy(Angle, o->Angle);
			Vector(0.f, 0.f, 0.f, o->Direction);

			if (vPriorColor)
			{
				VectorCopy(vPriorColor, o->Light);
			}
			else
			{
				Vector(1.f, 1.f, 1.f, o->Light);
			}

			if (Target == NULL)
			{
				VectorCopy(TargetPosition, o->TargetPosition);
			}
			else if (MODEL_SPEARSKILL == Type && o->SubType == 2)
			{
				VectorCopy(TargetPosition, o->TargetPosition);
				o->Target = Target;
			}
			else if (Type == MODEL_SPEARSKILL && (o->SubType == 4 || o->SubType == 9))
			{
				if (iChaIndex != -1)
					o->m_iChaIndex = iChaIndex;
				o->Target = Target;
			}
			else if (Type == MODEL_SPEARSKILL && (o->SubType == 10 || o->SubType == 11))
			{
				if (iChaIndex != -1)
				{
					o->m_iChaIndex = FindCharacterIndex(iChaIndex);
				}
				o->Target = Target;
			}
			else
			{
				o->Target = Target;
			}

			o->NumTails = 0;
			if (HasTimedRibbon(o)) s_Ribbons[i].Reset();
			float Matrix[3][4];
			vec3_t Position, p;

			bool bCreateStartTail = true;

			if (Type == BITMAP_FLARE + 1 && o->SubType == 8)
			{
				bCreateStartTail = false;
				o->NumTails = -1;
			}
			else if (Type == BITMAP_SCOLPION_TAIL)
			{
				bCreateStartTail = false;
				o->NumTails = -1;
			}
			else if (Type == BITMAP_JOINT_ENERGY && (o->SubType == 10 || o->SubType == 11))
			{
				bCreateStartTail = false;
				o->NumTails = -1;
			}
			else if (Type == BITMAP_JOINT_ENERGY && (o->SubType == 14 || o->SubType == 15))
			{
				bCreateStartTail = false;
				o->NumTails = -1;
			}
			else if (Type == BITMAP_JOINT_ENERGY && (o->SubType == 55 || o->SubType == 56))
			{
				bCreateStartTail = false;
				o->NumTails = -1;
			}
			else if (Type == BITMAP_JOINT_ENERGY && o->SubType == 57)
			{
				bCreateStartTail = false;
				o->NumTails = -1;
			}
			else if (Type == BITMAP_SWORDEFFOR2_BLUR)
			{
				bCreateStartTail = false;
				o->NumTails = -1;
			}

			if (Type == BITMAP_FLARE_FORCE && (o->SubType == 5 || o->SubType == 6 || o->SubType == 7))
			{
				bCreateStartTail = false;
			}

			if (Type == MODEL_SPEARSKILL && (o->SubType == 5 || o->SubType == 6 || o->SubType == 7))
			{
				bCreateStartTail = false;
			}

			if ((Type == BITMAP_FLASH) && (o->SubType == 6))
				bCreateStartTail = false;

			if (bCreateStartTail)
			{
				AngleMatrix(o->Angle, Matrix);
				Vector(-o->Scale * 0.5f, 0.f, 0.f, Position);
				VectorRotate(Position, Matrix, p);
				VectorAdd(o->Position, p, o->Tails[0][0]);

				Vector(o->Scale * 0.5f, 0.f, 0.f, Position);
				VectorRotate(Position, Matrix, p);
				VectorAdd(o->Position, p, o->Tails[0][1]);

				Vector(0.f, 0.f, -o->Scale * 0.5f, Position);
				VectorRotate(Position, Matrix, p);
				VectorAdd(o->Position, p, o->Tails[0][2]);

				Vector(0.f, 0.f, o->Scale * 0.5f, Position);
				VectorRotate(Position, Matrix, p);
				VectorAdd(o->Position, p, o->Tails[0][3]);
			}

			vec3_t BitePosition;
			switch (Type)
			{
			case BITMAP_SCOLPION_TAIL:
				o->Scale = Scale;
				o->LifeTime = 120;
				o->MaxTails = 28;
				o->Velocity = 3.f;
				break;
			case BITMAP_JOINT_ENERGY:
				o->Scale = Scale;
				switch (o->SubType)
				{
				case 0:
				case 1:
				case 6:
				case 7:
				case 12:
				case 13:
				case 16:
				case 44:
				case 45:
				case 46:
					o->LifeTime = 120;
					o->MaxTails = 8;
					o->Velocity = 3.f;
					if (o->SubType == 44)
					{
						o->LifeTime = 45;
						o->MaxTails = 20;
					}
					if (o->SubType == 12 || o->SubType == 13 || o->SubType == 16
						|| o->SubType == 46
						)
					{
						if (rand() % 2)
							o->MultiUse = 1;
						else
							o->MultiUse = -1;
						o->Velocity = 10.f;
						o->Angle[0] = (float)(rand() % 45);
						o->Angle[1] = (float)(rand() % 45);
					}
					break;
				case 9:
					Vector(0.2f, 0.2f, 0.2f, o->Light);
					o->LifeTime = 120;
					o->MaxTails = 8;
					o->Velocity = 3.f;
					break;
				case 17:
					o->Velocity = 0.f;
					o->LifeTime = 12;
					VectorCopy(o->Target->EyeLeft, o->Position);
					break;
				case 47:
				{
					o->Velocity = 0.f;
					o->LifeTime = 12;
					VectorCopy(o->Target->EyeRight, o->Position);
				}break;
				case 2:
				case 3:
				case 4:
				case 5:
				case 8:
				case 10:
				case 11:
				case 14:
				case 15:
				case 18:
				case 19:
				case 20:
				case 21:
				case 26:
				case 27:
				case 28:
				case 29:
				case 30:
				case 31:
				case 32:
				case 33:
					o->Velocity = 0.f;
					o->LifeTime = 999999999;
					if (o->SubType == 5) o->MaxTails = 10;
					else if (o->SubType == 10 || o->SubType == 11) o->MaxTails = 5;
					else if (o->SubType == 14 || o->SubType == 15) o->MaxTails = 15;
					else o->MaxTails = 20;
					if (o->SubType == 3 || o->SubType == 11 || o->SubType == 15)
					{
						o->MaxTails = 20;
						VectorCopy(o->Target->EyeRight, o->Position);
					}
					else if (o->SubType == 18 || o->SubType == 28)
					{
						o->MaxTails = 20;
						VectorCopy(o->Target->EyeLeft, o->Position);
					}
					else if (o->SubType == 19 || o->SubType == 29)
					{
						o->MaxTails = 20;
						VectorCopy(o->Target->EyeRight, o->Position);
					}
					else if (o->SubType == 20 || o->SubType == 30)
					{
						o->MaxTails = 20;
						VectorCopy(o->Target->EyeLeft2, o->Position);
					}
					else if (o->SubType == 21 || o->SubType == 31)
					{
						o->MaxTails = 20;
						VectorCopy(o->Target->EyeRight2, o->Position);
					}
					else if (o->SubType == 26 || o->SubType == 32)
					{
						o->MaxTails = 20;
						VectorCopy(o->Target->EyeLeft3, o->Position);
					}
					else if (o->SubType == 27 || o->SubType == 33)
					{
						o->MaxTails = 20;
						VectorCopy(o->Target->EyeRight3, o->Position);
					}
					else
					{
						VectorCopy(o->Target->EyeLeft, o->Position);
					}
					o->TexType = BITMAP_JOINT_ENERGY;
					if ((o->SubType >= 28 && o->SubType <= 33)
						)
					{
						o->TexType = BITMAP_FLARE;
					}
					break;
				case 22:
					o->Velocity = 0.f;
					o->LifeTime = 999999999;
					o->MaxTails = 10;
					VectorCopy(o->Target->EyeLeft, o->Position);
					break;
				case 23:
					o->Velocity = 0.f;
					o->LifeTime = 999999999;
					o->MaxTails = 10;
					VectorCopy(o->Target->EyeRight, o->Position);
					break;
				case 24:
					o->Velocity = 0.f;
					o->LifeTime = 999999999;
					o->MaxTails = 10;
					VectorCopy(o->Target->EyeLeft, o->Position);
					break;
				case 25:
					o->Velocity = 0.f;
					o->LifeTime = 999999999;
					o->MaxTails = 10;
					VectorCopy(o->Target->EyeRight, o->Position);
					break;
				case 40:
				case 41:
					o->Velocity = 0.f;
					o->LifeTime = 999999999;
					if (o->SubType == 5) o->MaxTails = 10;
					VectorCopy(TargetPosition, o->Position);
					break;
				case 42:
				{
					o->LifeTime = 100;
					o->MaxTails = 6;
					o->Velocity = 3.f;
				}
				break;
				case 43:
				{
					o->LifeTime = 100;
					o->MaxTails = 6;
					o->Velocity = 3.f;
					o->Scale = Scale;
				}
				break;
				case 48:
				case 49:
				case 50:
				case 51:
				case 52:
				case 53:
					o->LifeTime = 999999999;
					o->MaxTails = 3;
					Vector(0.5f, 0.5f, 0.9f, o->Light);
					break;
				case 54:
					o->Velocity = 0.f;
					o->LifeTime = 999999999;
					o->MaxTails = 30;
					o->TexType = BITMAP_SPARK + 1;
					switch (o->PKKey)
					{
					case 0:
						VectorCopy(o->Target->EyeRight2, o->Position);
						break;
					case 1:
						VectorCopy(o->Target->EyeLeft2, o->Position);
						break;
					case 2:
						VectorCopy(o->Target->EyeRight3, o->Position);
						break;
					case 3:
						VectorCopy(o->Target->EyeLeft3, o->Position);
						break;
					}
					break;
				case 55:
				case 56:
				{
					o->Velocity = 0.f;
					o->MaxTails = 8;
					o->LifeTime = 10;
					o->TexType = BITMAP_JOINT_ENERGY;

					switch (o->SubType)
					{
					case 55: VectorCopy(o->Target->EyeLeft, o->Position); break;
					case 56: VectorCopy(o->Target->EyeRight, o->Position); break;
					}
				}
				break;
				case 57:
				{
					o->Velocity = 0.f;
					o->MaxTails = iChaIndex;
					o->LifeTime = 10;
					o->TexType = BITMAP_JOINT_ENERGY;
				}
				break;
				}

				if (!vPriorColor)
				{
					switch (o->SubType)
					{
					case 0:
						Vector(0.4f, 0.3f, 0.2f, o->Light);
						break;
					case 1:
						Vector(0.1f, 0.1f, 0.5f, o->Light);
						break;
					case 2:
					case 3:
						Vector(0.5f, 0.1f, 1.f, o->Light);
						break;
					case 4:
						Vector(0.3f, 0.15f, 0.1f, o->Light);
						break;
					case 5:
						Vector(0.5f, 0.1f, 1.f, o->Light);
						break;
					case 6:
						Vector(0.4f, 0.3f, 0.2f, o->Light);
						break;
					case 8:
						Vector(1.f, 0.f, 0.5f, o->Light);
						break;
					case 10:
					case 11:
						Vector(1.f, 0.3f, 0.1f, o->Light);
						break;
					case 12:
					case 13:
						Vector(0.7f, 0.3f, 1.f, o->Light);
						break;
					case 14:
					case 15:
						Vector(1.0f, 0.1f, 0.1f, o->Light);
						break;
					case 16:
						Vector(0.4f, 0.2f, 0.4f, o->Light);
						break;
					case 17:
						Vector(0.8f, 0.2f, 1.0f, o->Light);
						break;
					case 18:
					case 19:
					case 20:
					case 21:
					case 26:
					case 27:
						Vector(0.8f, 0.5f, 1.0f, o->Light);
						break;
					case 42:
						Vector(0.0f, 0.0f, 0.0f, o->Light);
						break;
					case 43:
						Vector(2.5f, 0.0f, 0.0f, o->Light);
						break;
					case 46:
						Vector(0.1f, 0.25f, 0.1f, o->Light);
						break;
					case 47:
						Vector(0.9f, 0.f, 0.f, o->Light);
						break;
					}
				}
				break;
			case BITMAP_JOINT_HEALING:
				o->LifeTime = 12;
				o->Scale = Scale;
				o->MaxTails = 2;
				o->Velocity = 0.f;

				if (o->SubType == 4)
				{
					o->LifeTime = 30;
					Vector((float)(rand() % 64 - 32), -10.f, 0.f, o->TargetPosition);
				}
				else if (o->SubType == 5)
				{
					o->Scale += rand() % 10 - 5;
					o->Velocity = (float)(rand() % 20 + 6);
					o->LifeTime = rand() % 8 + 8;
					o->MaxTails = 8;
					Vector(1.f, 1.f, 1.f, o->Light);
				}
				else if (o->SubType == 6)
				{
					o->MaxTails = 4;
					Vector(1.f, 1.f, 0.5f, o->Light);
				}
				else if (o->SubType == 7)
				{
					o->MaxTails = 4;
					Vector(1.f, 1.f, 0.f, o->Light);
				}
				else if (o->SubType == 8)
				{
					o->LifeTime = 17;
					o->MaxTails = 3;
					o->Light[0] = 0.5f;
					o->Light[1] = 0.5f;
					o->Light[2] = (rand() % 128) / 255.f + 0.5f;
					VectorCopy(TargetPosition, o->TargetPosition);
					o->TargetPosition[2] += 100.f;
				}
				else if (o->SubType == 9)
				{
					o->LifeTime = 90;
					o->MaxTails = 20;
					o->NumTails = 0;
					o->MultiUse = (int)o->Angle[2];
					o->Velocity = 0.f;
					o->Direction[0] = 50.f;
					o->Light[0] = 1.f / (11.f);
					o->Light[1] = 0.5f / (11.f);
					o->Light[2] = 1.f / (11.f);
					VectorCopy(o->Target->Position, o->TargetPosition);
					VectorCopy(o->TargetPosition, o->Position);
				}
				else if (o->SubType == 10)
				{
					o->LifeTime = 80;
					o->MaxTails = 20;
					o->NumTails = 0;
					o->MultiUse = (int)o->Angle[2];
					o->Velocity = 0.f;
					o->Direction[0] = 80.f;
					if (o->MultiUse == 225 || o->MultiUse == 405)
					{
						o->Collision = true;
					}
					else
					{
						o->Collision = false;
					}
					o->Light[0] = 1.f / (11.f);
					o->Light[1] = 0.5f / (11.f);
					o->Light[2] = 1.f / (11.f);
					VectorCopy(o->Target->Position, o->TargetPosition);
					VectorCopy(o->TargetPosition, o->Position);
				}
				else if (o->SubType == 13)
				{
					o->LifeTime = 17;
					o->MaxTails = 10;
					o->Light[0] = 1.0f;
					o->Light[1] = 0.3f;
					o->Light[2] = 0.2f;
					VectorCopy(TargetPosition, o->TargetPosition);
					o->TargetPosition[2] += 200.f;
				}
				else if (o->SubType == 14)
				{
					o->LifeTime = 10;
					o->MaxTails = 10;
					o->Light[0] = 0.8f;
					o->Light[1] = 1.0f;
					o->Light[2] = 0.8f;
					VectorCopy(TargetPosition, o->TargetPosition);
				}
				else if (o->SubType == 15)
				{
					o->LifeTime = 10;
					o->Scale = Scale;
					o->MaxTails = 2;
					o->Velocity = 0.f;
				}
				else if (o->SubType == 16)
				{
					o->LifeTime = 10;
					o->Scale = Scale;
					o->MaxTails = 2;
					o->Velocity = 0.f;
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_MINUS;
				}
				else if (o->SubType == 17)
				{
					o->LifeTime = 17;
					o->MaxTails = 3;
					o->Light[0] = (rand() % 128) / 255.f + 0.6f;
					o->Light[1] = 0.1f;
					o->Light[2] = 0.f;
					VectorCopy(TargetPosition, o->TargetPosition);
					o->TargetPosition[2] += 100.f;
				}
				break;
			case BITMAP_2LINE_GHOST:
			{
				if (o->SubType == 0)
				{
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_MINUS;
					o->Velocity = 40.f + rand() % 20;
					if (rand() % 2 == 0)
						o->LifeTime = 67;
					else
						o->LifeTime = 75;
					o->MaxTails = 26;
					o->Scale = Scale + (rand() % 200 + 1);
					o->Direction[0] = 0;
					o->m_sTargetIndex = 2;

					if (rand() % 3 < 2)
					{
						Vector(0.5f, 0.5f, 0.5f, o->Light);
						CreateEffect(MODEL_DESAIR, o->Position, o->Angle, o->Light, 0, NULL, -1, 0, 0, 0, 1.f, i);
					}
				}
				else if (o->SubType == 1)
				{
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->Scale = Scale;
					o->LifeTime = 25 + rand() % 10;
					o->MaxTails = 15;
					o->Velocity = 20.f + rand() % 10;
					VectorCopy(o->Position, o->TargetPosition);

					vec3_t vAngle, vDir, vRandPos;
					Vector(0.f, 0.f, (float)(rand() % 360), vAngle);
					AngleMatrix(vAngle, Matrix);
					Vector(0.f, 300.0f, 0.f, vDir);
					VectorRotate(vDir, Matrix, vRandPos);

					o->Position[0] += (vRandPos[0]);
					o->Position[1] += (vRandPos[1]);
					o->Position[2] = (rand() % 100) + 200;
					o->TargetPosition[2] = o->Position[2] - (rand() % 100 - 100) * (rand() % 2 == 0 ? 1 : -1);

					VectorSubtract(o->TargetPosition, o->Position, o->Direction);

					o->Angle[2] = CreateAngle(o->Position[0], o->Position[1], o->TargetPosition[0], o->TargetPosition[1]);
				}
			}
			break;
			case BITMAP_JOINT_SPIRIT:
			case BITMAP_JOINT_SPIRIT2:
				o->RenderType = RENDER_TYPE_ALPHA_BLEND_MINUS;
				switch (o->SubType)
				{
				case MOBILE_EVIL_SPIRIT_SUBTYPE:
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_MINUS;
					o->TexType = BITMAP_EVIL_SPIRIT_BLACK_TRAIL;
					Vector(.90f, .90f, .90f, o->Light);
					[[fallthrough]];
				case 0:
					o->Weapon = CharacterMachine->PacketSerial;
					o->Velocity = (70.f);
					o->LifeTime = 49;
					o->Scale = Scale;
					o->MaxTails = 6;
					break;
				case 26: // Stage 6.2 - BLACK Evil Spirit only
					// Subtractive blend is important here: additive black is invisible.
					// This makes the spirit truly dark while the pulse/trail keeps it alive.
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_MINUS;
					o->RenderFace = RENDER_FACE_TWO;
					o->Weapon = CharacterMachine->PacketSerial;
					o->Velocity = (Scale >= 80.f) ? 82.f : 76.f;
					o->LifeTime = 54;
					o->Scale = Scale;
					o->MaxTails = (Scale >= 80.f) ? 11 : 8;
					if (Scale >= 80.f)
						Vector(0.92f, 0.92f, 0.92f, o->Light);
					else
						Vector(0.48f, 0.48f, 0.48f, o->Light);
					break;
				case 1:
					o->Velocity = 70.f;
					o->LifeTime = 49;
					o->Scale = Scale;
					o->MaxTails = 6;
					PlayBuffer(SOUND_BRANDISH_SWORD03);
					break;
				case 2:
				case 21:
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->RenderFace = RENDER_FACE_TWO;
					o->Velocity = 50.f;
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 3;
					Vector(0.5f, 0.5f, 0.5f, o->Light);
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 3:
					o->Velocity = 140.f;
					o->LifeTime = 49;
					o->Scale = Scale;
					o->MaxTails = 10;
					if (o->Type == BITMAP_JOINT_SPIRIT2)
					{
						Vector(1.f, 1.f, 1.f, o->Light);
					}
					else
					{
						o->RenderType = RENDER_TYPE_ALPHA_BLEND;
						Vector(1.0f, 0.5f, 0.1f, o->Light);
					}
					break;
				case 4:
				{
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->LifeTime = 0;
					o->Scale = Scale;
					o->MaxTails = 10;
					Vector(0.f, 0.f, 0.f, o->Angle);
					Vector(0.3f, 0.3f, 1.f, o->Light);
					o->StartPosition[0] = (TargetPosition[0] - o->Position[0]) / o->MaxTails;
					o->StartPosition[1] = (TargetPosition[1] - o->Position[1]) / o->MaxTails;
					o->StartPosition[2] = (TargetPosition[2] - o->Position[2]) / o->MaxTails;
					VectorCopy(o->StartPosition, Position);

					AngleMatrix(o->Angle, Matrix);

					for (int i = 0; i < (o->MaxTails - 1); i++)
					{
						if (o->Target == NULL)
						{
							Position[0] = o->StartPosition[0];
							Position[1] = o->StartPosition[1];
						}
						else
						{
							Position[0] = o->StartPosition[0];
							Position[1] = o->StartPosition[1];
						}
						VectorAdd(o->Position, Position, o->Position);
						CreateTail(o, Matrix);
						o->Position[0] -= (Position[0]);
						o->Position[0] += (o->StartPosition[0]);
						o->Position[1] -= (Position[1]);
						o->Position[1] += (o->StartPosition[1]);
					}
					VectorCopy(o->TargetPosition, o->Position);
				}
				break;
				case 5:
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->Weapon = CharacterMachine->PacketSerial;
					o->Velocity = 30.f;
					o->LifeTime = 49;
					o->Scale = Scale;
					o->MaxTails = 12;
					break;
				case 6:
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->RenderFace = RENDER_FACE_TWO;
					o->Velocity = 50.f;
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 5;
					o->PKKey = rand() % 5;

					if (o->PKKey)
					{
						o->m_bCreateTails = false;
					}

					switch (o->Skill)
					{
					case 0:
						Vector(0.3f, 0.3f, 1.f, o->Light);
						break;
					case 1:
						o->Velocity = 10.f;
						Vector(0.5f, 0.5f, 0.5f, o->Light);
						break;
					}
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 7:
					o->RenderFace = 0;
					o->Velocity = 10.f;
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 5;
					switch (o->Skill)
					{
					case 0:
						Vector(0.3f, 0.3f, 1.f, o->Light);
						break;
					case 1:
						o->Velocity = 10.f;
						Vector(0.5f, 0.5f, 0.5f, o->Light);
						break;
					}
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 8:
					o->LifeTime = 49;
					o->Scale = Scale;
					o->MaxTails = 15;
					break;
				case 9:
					o->RenderFace = RENDER_FACE_TWO;
					o->Velocity = 10.f;
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 15;
					Vector(1.f, 1.f, 1.f, o->Light);
					Vector(-90.f, 0.f, 0.f, o->Angle);
					Vector(0.f, 0.f, 0.f, o->Direction);
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 10:
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 6;
					break;
				case 11:
					o->Velocity = 0;
					o->LifeTime = 50;
					o->Scale = Scale;
					o->MaxTails = 1;
					break;
				case 12:
					o->Velocity = 0;
					o->LifeTime = 30;
					o->Scale = Scale;
					o->MaxTails = 1;
					break;
				case 13:
					if (o->Type == BITMAP_JOINT_SPIRIT)
					{
						o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					}
					o->Velocity = 40.f;
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 10;
					Vector(1.0f, 0.6f, 0.4f, o->Light);
					break;
				case 14:
				case 29: // Kundun continuous flame
					o->Velocity = 0;
					o->LifeTime = 10;
					o->Scale = Scale;
					o->MaxTails = 1;
					o->Angle[0] = 20;
					break;
				case 15:
					o->Velocity = 0;
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 1;
					break;
				case 16:
					o->Velocity = 0;
					o->LifeTime = 50;
					o->Scale = Scale;
					o->MaxTails = 1;
					break;
				case 17:
					o->Velocity = 0;
					o->LifeTime = 100;
					o->Scale = Scale;
					o->MaxTails = 1;
					break;
				case 18:
					if (o->Type == BITMAP_JOINT_SPIRIT2)
					{
						o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					}
					o->Velocity = 50.f;
					o->LifeTime = 39;
					o->Scale = Scale;
					o->MaxTails = 15;
					Vector(0.7f, 0.7f, 0.7f, o->Light);
					break;
				case 19:
					if (o->Type == BITMAP_JOINT_SPIRIT)
					{
						o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					}
					o->Velocity = 70.f;
					o->LifeTime = 49;
					o->Scale = Scale;
					o->MaxTails = 9;
					Vector(0.1f, 0.5f, 0.2f, o->Light);
					break;
				case 20:
					if (o->Type == BITMAP_JOINT_SPIRIT2)
					{
						o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					}
					o->LifeTime = 49;
					o->Scale = Scale;
					o->MaxTails = 15;
					break;
				case 22:
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->RenderFace = RENDER_FACE_TWO;
					o->Velocity = 60.f;
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 0;
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 23:
					o->RenderFace = 0;
					o->Velocity = 10.f;
					o->LifeTime = 20;
					o->Scale = Scale;
					o->MaxTails = 0;
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 24:
				{
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->RenderFace = RENDER_FACE_TWO;
					o->Velocity = 10.f;
					o->LifeTime = 160;
					o->Scale = Scale;
					o->MaxTails = 40;
					Vector(0.0f, 0.0f, 0.0f, o->Light);

					o->Position[0] += ((float)(rand() % 300 - 150));
					o->Position[1] += ((float)(rand() % 300 - 150));

					float fRargleScale = o->Scale / 70.f;
					if (0.9f <= fRargleScale)
					{
						vec3_t vLight;
						Vector(0.0f, 0.0f, 0.1f, vLight);
						CreateEffect(MODEL_SUMMONER_SUMMON_LAGUL, o->Position, o->Angle, vLight, 1, (OBJECT*)o, -1, 0, 0, 0, fRargleScale);
					}
				}
				break;
				case 25:
				{
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->TexType = BITMAP_SHINY;
					o->Velocity = 9.f;
					o->LifeTime = 26;
					o->Scale = Scale;
					o->MaxTails = 30;
					o->Skill = SkillIndex;
					Vector(0.9f, 0.8f, 1.f, o->Light);
					Vector(-90.f, 0.f, 0.f, o->Angle);
					Vector(0.f, 0.f, 0.f, o->Direction);
					VectorCopy(o->Position, o->StartPosition);
				}
				break;
				}
				break;
			case BITMAP_JOINT_LASER:
				o->bTileMapping = true;
				o->Velocity = 70.f;
				o->LifeTime = 49;
				o->Scale = Scale;
				o->MaxTails = 6;
				break;
			case BITMAP_JOINT_SPARK:
				switch (o->SubType)
				{
				case 0:
					o->Scale = 2.f;
					o->Velocity = (float)(rand() % 20 + 6);
					o->LifeTime = rand() % 8 + 8;
					o->MaxTails = 2;
					Vector(1.f, 1.f, 1.f, o->Light);
					break;
				case 1:
					o->Scale = 2.f;
					o->Velocity = (float)(rand() % 20 + 16);
					o->LifeTime = rand() % 4 + 4;
					o->MaxTails = 2;
					Vector(1.f, 1.f, 1.f, o->Light);
					break;
				case 2:
					o->Scale = 4.f;
					o->Velocity = 30.0f;
					o->LifeTime = rand() % 4 + 4;
					o->MaxTails = 2;
					Vector(0.3f, 0.3f, 1.f, o->Light);
					break;
				case 3:
					o->Scale = 2.f;
					o->Velocity = (float)(rand() % 20 + 6);
					o->LifeTime = rand() % 8 + 8;
					o->MaxTails = 2;
					Vector(1.f, 1.f, 1.f, o->Light);
					break;
				case 4:
					o->Scale = Scale * 2 + 4.f;
					o->Velocity = (float)(rand() % 5 + 4);
					o->LifeTime = rand() % 10 + 8;
					o->MaxTails = 4;
					Vector(1.f, 0.2f, 0.2f, o->Light);
					break;
				case 5:
					o->Scale = 2.f;
					o->Velocity = (float)(rand() % 20 + 6);
					o->LifeTime = rand() % 8 + 8;
					o->MaxTails = 2;
					Vector(0.7f, 0.1f, 0.1f, o->Light);
					break;
				}
				break;
			case BITMAP_SMOKE:
				o->Scale = Scale;
				Vector(1.f, 1.f, 1.f, o->Light);
				if (o->SubType == 0)
				{
					o->MaxTails = 20;
					o->LifeTime = 20;
					o->Velocity = 0.f;
					o->TexType = BITMAP_FLARE;
				}
				else if (o->SubType == 1)
				{
					o->MaxTails = 15;
					o->LifeTime = 15;
					o->Velocity = 0.f;
				}
				else if (o->SubType == 2)
				{
					o->MaxTails = 25;
					o->LifeTime = 22;
					o->Velocity = 0.f;
					o->TexType = BITMAP_FLARE;
					Vector(0.1f, 0.3f, 1.0f, o->Light);
				}
				break;
			case MODEL_FENRIR_SKILL_THUNDER:
				o->Scale = Scale;
				o->MaxTails = MAX_TAILS;
				o->Velocity = 50.f;
				o->LifeTime = 20;
				o->bTileMapping = true;

				if (o->SubType == 0)
				{
					o->TexType = BITMAP_JOINT_THUNDER;
					Vector(0.7f, 1.0f, 0.7f, o->Light);
				}
				else if (o->SubType == 1)
				{
					o->TexType = BITMAP_JOINT_THUNDER;
					Vector(1.0f, 0.6f, 0.6f, o->Light);
				}
				else if (o->SubType == 2)
				{
					o->TexType = BITMAP_JOINT_THUNDER;
					Vector(0.7f, 0.7f, 1.0f, o->Light);
				}
				else if (o->SubType == 3)
				{
					o->TexType = BITMAP_JOINT_THUNDER;
					Vector(0.9f, 0.9f, 0.3f, o->Light);
				}
				else if (o->SubType == 4)
				{
					o->TexType = BITMAP_FLASH;
					Vector(0.1f, 0.8f, 0.1f, o->Light);
				}
				else if (o->SubType == 5)
				{
					o->TexType = BITMAP_FLASH;
					Vector(1.0f, 0.3f, 0.2f, o->Light);
				}
				else if (o->SubType == 6)
				{
					o->TexType = BITMAP_FLASH;
					Vector(0.2f, 0.3f, 1.0f, o->Light);
				}
				else if (o->SubType == 7)
				{
					o->TexType = BITMAP_FLASH;
					Vector(0.8f, 0.8f, 0.1f, o->Light);
				}
				break;
			case BITMAP_JOINT_LASER + 1:
				o->bTileMapping = true;
				break;
			case BITMAP_BLUR + 1:
				o->Scale = 60.f;
				o->Velocity = 40.f;
				o->MaxTails = MAX_TAILS;
				o->LifeTime = 2;
				if (o->SubType == 0)
				{
					Vector(1.f, 1.f, 1.f, o->Light);
				}
				else if (o->SubType == 3)
				{
					o->LifeTime = 20;
					o->Velocity = 0.f;
					Vector(1.f, 1.f, 1.f, o->Light);
				}
				else
				{
					if (o->Type == BITMAP_JOINT_LASER + 1)
					{
						Vector(.35f, .1f, 1.f, o->Light);
					}
					else
					{
						Vector(0.f, 0.3f, 1.f, o->Light);
					}
				}
				break;

			case BITMAP_JOINT_THUNDER:
				o->Scale = Scale;
				o->MaxTails = MAX_TAILS;
				o->Velocity = 50.f;
				switch (o->SubType)
				{
				case 0:
				case 20:
					o->LifeTime = 2;
					break;
				case 1:
					o->Velocity = 20.f + (float)(rand() % 10);
					o->LifeTime = rand() % 8 + 8;
					break;
				case 2:
					o->LifeTime = 2;
					Vector(1.f, 0.1f, 0.f, o->Light);
					Vector(0.f, -150.f, 0.f, BitePosition);
					gmClientModels->GetModel(MODEL_PLAYER)->TransformPosition(o->Target->BoneTransform[33], BitePosition, o->TargetPosition, true);
					break;
				case 3:
					o->Velocity = SkillIndex;
					o->PKKey = -1;
					o->LifeTime = PKKey;
					o->MaxTails = SkillIndex;
					Vector(0.5f, 0.5f, 1.f, o->Light);
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 4:
					o->Velocity = 60.f;
					o->LifeTime = 20;
					o->MaxTails = 10;
					Vector(0.f, 0.f, 0.f, o->Direction);
					Vector(0.5f, 0.5f, 1.f, o->Light);
					VectorCopy(TargetPosition, o->TargetPosition);
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 5:
					o->Velocity = -60.f;
					o->LifeTime = 20;
					o->MaxTails = 10;
					Vector(0.f, 0.f, 0.f, o->Direction);
					Vector(0.5f, 0.5f, 1.f, o->Light);
					VectorCopy(TargetPosition, o->TargetPosition);
					VectorCopy(o->Position, o->StartPosition);
					o->TargetPosition[2] += (600.f);
					break;
				case 6:
					o->LifeTime = rand() % 20 + 6;
					o->m_bCreateTails = false;
					o->Velocity = 15.f + (float)(rand() % 10);
					o->Light[0] = (rand() % 10) / 15.f + 0.1f;
					o->Light[1] = o->Light[0];
					o->Light[2] = o->Light[0];
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 7:
					o->bTileMapping = TRUE;
					o->Velocity = 5.f;
					o->MaxTails = 3;
					o->LifeTime = 1;
					Vector(0.5f, 0.5f, 1.f, o->Light);
					VectorCopy(o->Position, o->StartPosition);
					MoveHumming(o->Position, o->Angle, o->TargetPosition, 360.f);
					break;
				case 8:
					o->Scale = 5.f;
					o->Velocity = (float)(rand() % 10 + 6);
					o->LifeTime = rand() % 8 + 8;
					o->MaxTails = 2;
					Vector(1.f, 1.f, 1.f, o->Light);
					break;
				case 9:
				{
					o->Velocity = 80.f + (float)(rand() % 20);
					o->LifeTime = 30;

					o->Light[0] = (rand() % 10) / 15.f + 0.1f;
					o->Light[1] = o->Light[0];
					o->Light[2] = o->Light[0];
					VectorCopy(o->Position, o->StartPosition);
				}
				break;
				case 10:
				{
					o->bTileMapping = TRUE;
					o->LifeTime = 0;
					o->Scale = Scale;
					o->MaxTails = 10;
					Vector(0.f, 0.f, 0.f, o->Angle);
					Vector(0.3f, 0.3f, 1.f, o->Light);
					o->StartPosition[0] = (TargetPosition[0] - o->Position[0]) / o->MaxTails;
					o->StartPosition[1] = (TargetPosition[1] - o->Position[1]) / o->MaxTails;
					o->StartPosition[2] = (TargetPosition[2] - o->Position[2]) / o->MaxTails;
					VectorCopy(o->StartPosition, Position);

					AngleMatrix(o->Angle, Matrix);

					for (int i = 0; i < (o->MaxTails - 1); i++)
					{
						if (o->Target == NULL)
						{
							Position[0] = o->StartPosition[0] + rand() % 8 - 4;
							Position[1] = o->StartPosition[1] + rand() % 8 - 4;
						}
						else
						{
							Position[0] = o->StartPosition[0] + rand() % 16 - 8;
							Position[1] = o->StartPosition[1] + rand() % 16 - 8;
						}
						VectorAdd(o->Position, Position, o->Position);
						CreateTail(o, Matrix);
						o->Position[0] -= (Position[0]);
						o->Position[0] += (o->StartPosition[0]);
						o->Position[1] -= (Position[1]);
						o->Position[1] += (o->StartPosition[1]);
					}
					VectorCopy(o->TargetPosition, o->Position);
				}
				break;
				case 11:
					Vector(1.0f, 0.5f, 0.1f, o->Light);
					o->LifeTime = 2;
					break;
				case 12:
					Vector(1.0f, 0.1f, 0.1f, o->Light);
					o->LifeTime = 10;
					break;
				case 13:
					Vector(1.0f, 0.1f, 0.1f, o->Light);
					o->LifeTime = 2;
					o->SubType = 11;
					break;
				case 14:
				{
					o->LifeTime = 0;
					o->Scale = Scale;
					o->MaxTails = 10;
					Vector(0.f, 0.f, 0.f, o->Angle);
					Vector(0.3f, 0.3f, 1.f, o->Light);
					o->StartPosition[0] = (TargetPosition[0] - o->Position[0]) / o->MaxTails;
					o->StartPosition[1] = (TargetPosition[1] - o->Position[1]) / o->MaxTails;
					o->StartPosition[2] = (TargetPosition[2] - o->Position[2]) / o->MaxTails;
					VectorCopy(o->StartPosition, Position);

					AngleMatrix(o->Angle, Matrix);

					for (int i = 0; i < (o->MaxTails - 1); i++)
					{
						if (o->Target == NULL)
						{
							Position[0] = o->StartPosition[0];
							Position[1] = o->StartPosition[1];
						}
						else
						{
							Position[0] = o->StartPosition[0];
							Position[1] = o->StartPosition[1];
						}
						VectorAdd(o->Position, Position, o->Position);
						CreateTail(o, Matrix);
						o->Position[0] -= (Position[0]);
						o->Position[0] += (o->StartPosition[0]);
						o->Position[1] -= (Position[1]);
						o->Position[1] += (o->StartPosition[1]);
					}
					VectorCopy(o->TargetPosition, o->Position);
				}
				break;
				case 15:
					o->RenderFace = 0;
					o->LifeTime = 80;
					o->MaxTails = 0;
					o->MultiUse = 0;

					for (int j = 0; j < MAX_CHARACTERS_CLIENT; j++)
					{
						CHARACTER* tc = gmCharacters->GetCharacter(j);
						OBJECT* to = &tc->Object;

						float dx = o->Position[0] - to->Position[0];
						float dy = o->Position[1] - to->Position[1];
						float Distance = sqrtf(dx * dx + dy * dy);
						if (Distance <= 400 && to->Live && tc->Dead == 0 && to->Kind == KIND_MONSTER && to->Visible && to != Target)
						{
							o->TargetIndex[(int)o->MultiUse] = j;
							o->MultiUse++;
						}

						if (o->MultiUse > 5) break;
					}
					o->Weapon = o->MultiUse * 15;
					o->MultiUse = 0;

					VectorCopy(TargetPosition, o->StartPosition);
					o->StartPosition[2] += (150.f);
					break;
				case 16:
					o->Velocity = 20.f + (float)(rand() % 10);
					o->LifeTime = rand() % 2 + 2;
					break;
				case 17:
					o->Velocity = 20.f + (float)(rand() % 10);
					o->LifeTime = 10;
					break;
				case 18:
					o->Velocity = 80.f;
					o->MaxTails = 5;
					o->LifeTime = 10;
					o->Light[0] = o->Light[1] = o->Light[2] = 1.0f;
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 19:
				{
					o->MaxTails = 30;
					o->LifeTime = 2;
					o->Velocity = o->Scale * 3.0f;
					VectorCopy(o->Position, o->StartPosition);
				}
				break;
				case 21:
					o->LifeTime = 2;
					Vector(1.f, 0.5f, 0.4f, o->Light);
					Vector(0.f, -150.f, 0.f, BitePosition);
					gmClientModels->GetModel(MODEL_PLAYER)->TransformPosition(o->Target->BoneTransform[33], BitePosition, o->TargetPosition, true);
					break;
				case 22:
				case 23:
				case 24:
					o->LifeTime = 15;
					o->Scale = Scale + (rand() % 50 + 50) * 0.1f;
					o->MaxTails = 30;
					o->Velocity = 20.f;
					break;
				case 25:
				{
					o->LifeTime = 20;
					o->MaxTails = 8;
					o->Velocity = 20.f + (float)(rand() % 10);
				}
				break;
				case 26:
					o->Velocity = 20.f + (float)(rand() % 10);
					o->LifeTime = rand() % 8 + 8;
					break;
				case 27:
				case 28:
				{
					o->LifeTime = 2;
					VectorCopy(vPriorColor, o->Light);
				}
				break;
				case 33:
					Vector(0.3f, 0.3f, 1.0f, o->Light);
					o->Velocity = 20.f + (float)(rand() % 10);
					o->LifeTime = rand() % 2 + 2;
					break;
				}
				break;
			case BITMAP_JOINT_THUNDER + 1:
				o->Scale = Scale;
				o->TexType = BITMAP_JOINT_THUNDER;

				if (o->SubType == 0)
				{
					o->MaxTails = MAX_TAILS;
					o->Velocity = 80.f + (float)(rand() % 20);
					o->LifeTime = 20;
					o->Light[2] = (float)o->MaxTails;
					VectorCopy(o->Position, o->StartPosition);
				}
				else if (o->SubType == 1 || o->SubType == 2 || o->SubType == 3 || o->SubType == 5 || o->SubType == 6 || o->SubType == 7)
				{
					o->MaxTails = MAX_TAILS;
					o->LifeTime = 20;
					o->Position[0] += ((float)(rand() % 10 - 5));
					o->Position[1] += (rand() % 10 - 5);

					if (o->SubType == 7)
					{
						o->m_bCreateTails = false;
						o->Position[2] += (1050.0f);
					}
					else
					{
						o->Position[2] += (800.f);
					}
					Vector(0.f, 0.f, 0.f, o->Angle);
					VectorCopy(TargetPosition, o->TargetPosition);

					if (o->SubType == 1)
					{
						o->m_bCreateTails = false;
					}
					VectorCopy(o->Position, o->StartPosition);

					if (o->SubType == 5)
					{
						Vector(1.f, 0.5f, 0.2f, o->Light);
					}
					else if (o->SubType == 6)
					{
						o->Velocity = 0.3f;
						Vector(1.0f, 1.0f, 1.0f, o->Light);
						o->Position[2] += (700.f);
					}
				}
				else if (o->SubType == 4)
				{
					o->MaxTails = MAX_TAILS;
					o->LifeTime = 20;
					o->m_bCreateTails = false;
					o->byOnlyOneRender = 2;
					o->TargetIndex[0] = (int)(o->MaxTails / 1.5f);
					o->TargetIndex[1] = o->MaxTails - 1;
					o->StartPosition[0] = (float)(1.f / o->MaxTails);
					o->StartPosition[1] = (float)(1.f / (o->MaxTails - o->TargetIndex[0] - 1));
					Vector(0.f, 0.f, 0.f, o->Angle);
					Vector(1.f, 0.8f, 1.f, o->Light);
					VectorCopy(TargetPosition, o->TargetPosition);
					o->TargetPosition[2] += (100.f);
					Angle[2] = CreateAngle(o->Position[0], o->Position[1], o->TargetPosition[0], o->TargetPosition[1]);
				}
				else if (o->SubType == 8)
				{
					o->MaxTails = MAX_TAILS;
					o->LifeTime = 20;
					o->m_bCreateTails = false;

					o->Position[0] += ((float)(rand() % 10 - 5));
					o->Position[1] += (rand() % 10 - 5);
					o->Position[2] += (1100.0f);

					Vector(0.f, 0.f, 0.f, o->Angle);
					VectorCopy(TargetPosition, o->TargetPosition);
					VectorCopy(o->Position, o->StartPosition);
				}
				else if (o->SubType == 9)
				{
					o->MaxTails = MAX_TAILS;
					o->LifeTime = 20;
					o->m_bCreateTails = false;

					o->Position[0] -= (50.0f);

					Vector(0.f, 0.f, 0.f, o->Angle);
					VectorCopy(TargetPosition, o->TargetPosition);
					VectorCopy(o->Position, o->StartPosition);
				}
				else if (o->SubType == 10)
				{
					o->MaxTails = MAX_TAILS;
					o->LifeTime = 20;
					o->m_bCreateTails = false;

					o->Position[1] -= (350.0f);

					Vector(0.f, 0.f, 0.f, o->Angle);
					VectorCopy(TargetPosition, o->TargetPosition);
					VectorCopy(o->Position, o->StartPosition);
				}
				else if (o->SubType == 11)
				{
					o->Velocity = 80.f + (float)(rand() % 20);
					o->Light[2] += (0.2f);
					o->LifeTime = 5;
					o->MaxTails = 30;
					VectorCopy(o->Position, o->StartPosition);
					VectorCopy(TargetPosition, o->TargetPosition);
				}
				else if (o->SubType == 12)
				{
					o->Velocity = 80.f + (float)(rand() % 20);
					o->Light[2] = (float)o->MaxTails;
					o->MaxTails = 30;
					o->LifeTime = 4;
					o->m_bCreateTails = false;
					VectorCopy(o->Position, o->StartPosition);

					vec3_t p1, p2;
					Vector(0.f, o->Scale / 1.0f, 0.f, p1);
					AngleMatrix(o->Angle, Matrix);
					VectorRotate(p1, Matrix, p2);

					Vector(p2[0] * o->Scale / 2.0f, p2[1] * o->Scale / 2.0f, p2[2] * o->Scale / 2.0f, p2);
					VectorAdd(o->Position, p2, o->Position);
					VectorCopy(o->Position, o->StartPosition);

					int iScale = 1;
					iScale = (int)(o->Scale / 4.0f);
					o->TargetPosition[0] = TargetPosition[0] + rand() % (iScale * 2) - iScale;
					o->TargetPosition[1] = TargetPosition[1] + rand() % (iScale * 2) - iScale;
					o->TargetPosition[2] = TargetPosition[2] + rand() % (iScale * 2) - iScale;
				}
				break;
			case BITMAP_JOINT_FIRE:
				o->Scale = 70.f;
				o->Velocity = 50.f;
				o->MaxTails = 8;
				o->LifeTime = 20;
				Vector(0.f, 0.f, 130.f, BitePosition);
				VectorAdd(o->TargetPosition, BitePosition, o->TargetPosition);
				break;
			case BITMAP_SPARK + 1:
				o->LifeTime = 100;
				o->MaxTails = 20;
				o->Scale = 10.f;
				if (o->SubType == 0)
				{
					o->Direction[2] = (float)(rand() % 20 + 35);
					o->Scale = rand() % 20 + 20.f;
					o->LifeTime = 25;
				}
				else if (o->SubType == 1)
				{
					o->Scale = Scale;
					o->Velocity = (float)(rand() % 55 + 14);
					o->LifeTime = rand() % 10 + 8;
					o->MaxTails = 4;
				}
				Vector(1.f, 1.f, 1.f, o->Light);
				VectorCopy(o->Position, o->TargetPosition);
				break;
			case MODEL_SPEARSKILL:
				if (o->SubType != 18)
					VectorCopy(o->Target->Position, o->TargetPosition);
				switch (o->SubType)
				{
				case 0:
					Vector(1.f, 1.f, 1.f, o->Light);
					o->LifeTime = 999999;
					o->MaxTails = 30;
					o->TexType = BITMAP_FLARE_BLUE;
					break;
				case 4:
				case 9:
					Vector(.4f, .8f, .2f, o->Light);
					o->LifeTime = 10000;
					o->MaxTails = 30;
					o->TexType = BITMAP_FLARE_BLUE;
					break;
				case 10:
				case 11:
					Vector(1.f, 0.6f, 0.6f, o->Light);
					o->LifeTime = 10000;
					o->MaxTails = 30;
					o->TexType = BITMAP_LUCKY_SEAL_EFFECT;
					break;
				case 1:
					Vector(.2f, .2f, .2f, o->Light);
					o->LifeTime = 999999;
					o->MaxTails = 30;
					o->TexType = BITMAP_JOINT_SPIRIT;
					break;
				case 18:
				{
					o->LifeTime = DeathStabJointLifetime;
					o->MaxTails = 0;
					o->NumTails = 0;
					o->Scale = Scale;
					o->TexType = BITMAP_FLARE_FORCE;
					o->m_bCreateTails = false;
					o->byOnlyOneRender = 1;
					VectorCopy(o->Position, o->StartPosition);
					UpdateDeathStabJoint(o);
					break;
				}
				case 2:
					VectorCopy(TargetPosition, o->TargetPosition);
					Vector(1.0f, 0.3f, 0.3f, o->Light);
					o->LifeTime = 20;
					o->MaxTails = 5;
					o->TexType = BITMAP_FLARE_FORCE;
					break;
				case 3:
					if (o->Target != NULL)
					{
						VectorCopy(o->Target->Light, o->Light);
					}
					else
					{
						Vector(0.5f, 0.f, 0.f, o->Light);
					}
					Vector(-90.f, 0.f, 0.f, o->Angle);
					Vector(0.f, (float)(rand() % 500), 0.f, o->Direction);
					o->Velocity = rand() % 5 + 5.f;
					o->LifeTime = 999999;
					o->MaxTails = 30;
					o->TexType = BITMAP_JOINT_SPIRIT;
					break;
				case 5:
				case 6:
				case 7:
					o->RenderFace = RENDER_FACE_ONE;
					o->LifeTime = 60;
					o->MaxTails = 30;
					o->Weapon = 0;
					o->m_bCreateTails = false;

					if (o->SubType == 5)
					{
						Vector(1.f, 1.f, 0.8f, o->Light);
						o->TexType = BITMAP_FLARE + 1;
					}
					else if (o->SubType == 6)
					{
						Vector(1.f, 0.8f, 1.f, o->Light);
						o->TexType = BITMAP_FLARE + 1;
					}
					else if (o->SubType == 7)
					{
						Vector(0.8f, 1.0f, 1.0f, o->Light);
						o->TexType = BITMAP_FLARE + 1;
					}
					Vector(0.f, 800.f, 0.f, o->Direction);
					VectorCopy(TargetPosition, o->StartPosition);

					AngleMatrix(o->Angle, Matrix);
					VectorRotate(o->Direction, Matrix, Position);
					VectorAdd(o->StartPosition, Position, o->Position);

					o->NumTails = -1;
					CreateTail(o, Matrix);
					break;
				case 8:
					o->RenderFace = RENDER_FACE_ONE;
					o->LifeTime = 40;
					o->MaxTails = 30;
					o->m_bCreateTails = false;

					Vector(0.5f, 0.5f, 0.5f, o->Light);
					o->TexType = BITMAP_LIGHT;
					Vector(0.f, -40.f, 0.f, o->Direction);
					VectorCopy(TargetPosition, o->StartPosition);

					AngleMatrix(o->Angle, Matrix);
					VectorRotate(o->Direction, Matrix, Position);
					VectorAdd(o->StartPosition, Position, o->Position);
					break;
				case 14:
					VectorCopy(vPriorColor, o->Light);
					o->LifeTime = 100;
					o->MaxTails = 30;
					o->TexType = BITMAP_LIGHT;
					break;
				case 15:
					Vector(1.0f, 1.0f, 1.0f, o->Light);
					o->LifeTime = 100;
					o->MaxTails = 20;
					o->TexType = BITMAP_JOINT_SPIRIT;
					VectorCopy(o->Target->Owner->Position, o->StartPosition);
					break;
				case 16:
					Vector(1.f, 1.f, 0.f, o->Light);
					o->LifeTime = 100;
					o->MaxTails = 30;
					o->TexType = BITMAP_LIGHT;
					break;
				case 17:
					Vector(0.7f, 0.2f, 1.f, o->Light);
					o->LifeTime = 100;
					o->MaxTails = 20;
					o->TexType = BITMAP_JOINT_SPIRIT;
					VectorCopy(o->Target->Owner->Position, o->StartPosition);
					break;
				}
				o->Scale = Scale;
				break;
			case BITMAP_FLARE:
			case BITMAP_FLARE_BLUE:
				o->LifeTime = 100;
				o->MaxTails = 20;
				o->Scale = 10.f;
				if (o->SubType == 0 || o->SubType == 18)
				{
					if (o->Type == BITMAP_FLARE && o->SubType == 18)
					{
						o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					}

					o->Scale = Scale;
					o->Direction[2] = (rand() % 150) / 100.f;
					o->Direction[1] = (float)(rand() % 500 - 250);
					o->Velocity = 40.f;

					if (o->Scale > 10.f)
					{
						o->LifeTime = 50;
						o->Direction[2] = (rand() % 250 + 200) / 100.f;
					}

					VectorCopy(o->Target->Light, o->Light);
				}
				else if (o->SubType == 20)
				{
					if (o->Target == NULL)
					{
						o->Live = false;
						break;
					}
					o->LifeTime = 30;
					o->MaxTails = 10;
					o->Scale = Scale;
					o->TexType = BITMAP_FIRECRACKER;

					Vector(0.8f, 0.3f, 1.f, o->Light);

					BMD* b = gmClientModels->GetModel(o->Target->Type);
					if (b)
					{
						vec3_t p;
						Vector(0.0f, 0.0f, 0.0f, p);
						b->TransformPosition(o->Target->BoneTransform[33], p, o->Position, true);
					}
				}
				else if (o->SubType == 10)
				{
					o->Scale = Scale;
					o->Direction[2] = (rand() % 150) / 100.f;
					o->Direction[1] = (float)(rand() % 500 - 250);
					if (o->SubType == 25)
						o->Velocity = 140.f;
					else
						o->Velocity = 40.f;

					if (o->Scale > 10.f)
					{
						o->LifeTime = 50;
						o->Direction[2] = (rand() % 250 + 200) / 100.f;
					}

					VectorCopy(o->Target->Light, o->Light);
				}
				else if (o->SubType == 14 || o->SubType == 15)
				{
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					o->Scale = Scale;
					o->TexType = BITMAP_JOINT_SPIRIT;
					o->Direction[2] = (rand() % 150) / 100.f;
					o->Direction[1] = (float)(rand() % 500 - 250);
					o->Velocity = 30.f;

					Vector(0.2f, 0.4f, 0.8f, o->Light);

					if (o->Scale > 10.f)
					{
						o->Direction[2] = (rand() % 250 + 150) / 100.f;
					}
					o->LifeTime = 20;
					o->Position[2] += (rand() % 25);
				}
				else if (o->SubType == 16)
				{
					o->LifeTime = 60;
					o->m_bCreateTails = false;
					Vector(0.1f, 0.1f, 0.1f, o->Light);
					VectorCopy(TargetPosition, o->TargetPosition);
					o->Scale = Scale;
					for (int j = 0; j < o->MaxTails; ++j)
					{
						o->Position[2] += (50.f);
						CreateTail(o, Matrix);
					}
				}
				else if (o->SubType == 17)
				{
					o->Position[0] += (rand() % 500 - 500);
					o->Position[1] += (rand() % 500 - 500);
					o->Direction[0] = 0.f;
					o->Direction[1] = 0.f;
					o->Direction[2] = 0.f;
					o->Velocity = (rand() % 200 + 10) / 25.f;
					o->Scale = Scale;
					o->LifeTime = 20 + rand() % 10;
					Vector(0.f, 0.f, 1.f, o->Light);
				}
				else if (o->SubType == 2 || o->SubType == 24 || o->SubType == 50 || o->SubType == 51)
				{
					if (o->SubType == 24)
						o->TexType = BITMAP_FLARE_RED;
					else if (o->SubType == 50 || o->SubType == 51)
						o->TexType = BITMAP_FLARE_BLUE;
					o->Direction[2] = (float)(rand() % 20 + 35);
					o->Scale = Scale;
					o->LifeTime = 25 + rand() % 50;
					Vector(1.f, 1.f, 1.f, o->Light);
				}
				else if (o->SubType == 41)
				{
					o->Scale = Scale;
					o->LifeTime = 40;
					o->MaxTails = MAX_TAILS;
					float rbias = (float)(rand() % 300) / 1000;
					float gbias = (float)(rand() % 300) / 1000;
					Vector(1.f - rbias, 1.f - gbias, 1.f, o->Light);
					o->Direction[2] = (float)(rand() % 5 + 5);
				}
				else if (o->SubType == 42)
				{
					o->Direction[1] = -15.f;
					AngleMatrix(o->Angle, Matrix);
					VectorRotate(o->Direction, Matrix, Position);
					VectorAdd(o->Position, Position, o->Position);
					VectorCopy(o->Position, o->StartPosition);
					o->Direction[1] = -50.f;
					o->m_bCreateTails = false;
					o->Scale = Scale;
					Vector(1.f, 1.f, 1.f, o->Light);
				}
				else if (o->SubType == 19)
				{
					o->Direction[2] = -(float)(rand() % 20 + 35);
					o->Scale = Scale;
					o->LifeTime = 25 + rand() % 50;
					Vector(1.f, 1.f, 1.f, o->Light);
				}
				else if (o->SubType == 3)
				{
					o->Velocity = 50.f;
					o->Scale = Scale;
					o->LifeTime = 5;
					o->MaxTails = 10;

					float Matrix[3][4];
					Vector(0.f, 45.f, -90.f, o->Angle);
					AngleMatrix(o->Angle, Matrix);
					Vector(0.f, 100, 0.f, p);
					VectorRotate(p, Matrix, Position);
					VectorAdd(o->Position, Position, o->Position);

					CreateSprite(BITMAP_SHINY + 1, o->Position, (float)(rand() % 8 + 8) * 0.3f, o->Light, NULL, (float)(rand() % 360));
					Vector(1.f, 1.f, 1.f, o->Light);
					o->Angle[0] *= (-1.f);
					o->Angle[1] *= (-1.f);
					o->Angle[2] *= (-1.f);
				}
				else if (o->SubType == 4 || o->SubType == 6 || o->SubType == 12)
				{
					o->Scale = Scale;
					if (o->SubType == 12)
					{
						o->LifeTime = 70;
						o->MaxTails = 50;
						Vector(0.1f, 0.1f, 1.f, o->Light);
						o->Direction[0] = (float)(rand() % 360);
						o->Direction[1] = -4.f * (float)sinf(-o->Angle[2] * Q_PI / 180.0f);
						o->Direction[2] = -4.f * (float)cosf(-o->Angle[2] * Q_PI / 180.0f);
					}
					else
					{
						if (o->SubType == 6)
						{
							o->LifeTime = 20;
							o->MaxTails = 30;
							if (o->Type == BITMAP_FLARE_BLUE)
							{
								o->LifeTime = 15;
								o->MaxTails = 15;
							}
							Vector(1.f, 1.f, 1.f, o->Light);
						}
						else
						{
							o->LifeTime = 110;
							o->MaxTails = 200;
							VectorCopy(o->Target->Light, o->Light);
						}
						o->Direction[0] = (float)(rand() % 360);
						o->Direction[1] = -2.0f * (float)sinf(-o->Angle[2] * Q_PI / 180.0f);
						o->Direction[2] = -2.0f * (float)cosf(-o->Angle[2] * Q_PI / 180.0f);
					}
				}
				else if (o->SubType == 5)
				{
					o->LifeTime = 2;
					o->MaxTails = 3;
					o->Direction[2] = -(float)(rand() % 3 + 40);
					Vector(1.f, 1.f, 1.f, o->Light);
				}
				else if (o->SubType == 7)
				{
					Vector(0.2f, 0.2f, 1.0f, o->Light);
					o->MultiUse = rand() % 10;
					o->LifeTime = 30 + o->MultiUse;
					o->MaxTails = 15;
					o->Direction[0] = (float)(rand() % 3000);
					o->Scale = 30.f;
				}
				else if (o->SubType == 8)
				{
					Vector(0.f, 0.f, 0.f, o->Angle);
					Vector(0.f, 0.f, 0.f, o->Direction);
					VectorCopy(o->Position, o->StartPosition);

					Vector(0.f, -50.f, 0.f, p);
					AngleMatrix(o->TargetPosition, Matrix);
					VectorRotate(p, Matrix, Position);
					VectorAdd(o->StartPosition, Position, o->Position);
				}
				else if (o->SubType == 9)
				{
					o->LifeTime = 0;
					o->Scale = Scale;
					o->MaxTails = 10;
					Vector(0.f, 0.f, 0.f, o->Angle);
					Vector(0.3f, 0.3f, 1.f, o->Light);
					o->StartPosition[0] = (TargetPosition[0] - o->Position[0]) / o->MaxTails;
					o->StartPosition[1] = (TargetPosition[1] - o->Position[1]) / o->MaxTails;
					o->StartPosition[2] = (TargetPosition[2] - o->Position[2]) / o->MaxTails;

					AngleMatrix(o->Angle, Matrix);

					for (int i = 0; i < o->MaxTails; i++)
					{
						VectorAdd(o->Position, o->StartPosition, o->Position);
						CreateTail(o, Matrix);
					}
				}
				else if (o->SubType == 11)
				{
					Vector(0.2f, 0.2f, 1.0f, o->Light);
					o->MultiUse = 0;
					o->LifeTime = 30;
					o->MaxTails = 15;
					o->Direction[0] = (float)(rand() % 3000);
					o->Scale = 30.f;
				}
				else if (o->SubType == 25)
				{
					Vector(0.9f, 0.4f, 0.6f, o->Light);
					o->MultiUse = 0;
					o->LifeTime = 30;
					o->MaxTails = 15;
					o->Direction[0] = (float)(rand() % 3000);
					o->Scale = 30.f;
				}
				else if (o->SubType == 13)
				{
					o->Direction[2] = (float)(rand() % 20 + 35);
					o->Scale = Scale;
					o->LifeTime = 25 + rand() % 50;
					Vector(0.5f, 0.5f, 0.5f, o->Light);
				}
				else if (o->SubType == 23)
				{
					o->LifeTime = 20 + (4 - PKKey);
					o->Scale = Scale;
					o->MaxTails = 15;
					o->NumTails = -1;
					o->Velocity = 0.f;
					o->Direction[0] = 1.f;
					o->Direction[1] = 5.f;
					o->Direction[2] = 1.f;
					o->m_bCreateTails = false;

					VectorCopy(o->Angle, o->HeadAngle);

					o->MultiUse = PKKey;
					switch (PKKey)
					{
					case 0: o->HeadAngle[2] += (90.f); o->Position[2] += (200.f); break;
					case 1: o->HeadAngle[2] += (90.f); o->Position[2] += (10.f); break;
					case 2: o->HeadAngle[2] -= (90.f); o->Position[2] += (200.f); break;
					case 3: o->HeadAngle[2] -= (90.f); o->Position[2] += (10.f); break;
					case 4: o->HeadAngle[2] += (180.f); o->Position[2] += (100.f); break;
					case 5:
						o->HeadAngle[0] = 90.f;
						o->Position[2] += (100.f);
						o->LifeTime = 10;
						o->MaxTails = 20;
						o->RenderFace = RENDER_FACE_TWO;
						break;
					}
					VectorCopy(o->Position, o->StartPosition);
				}
				else if (o->SubType == 43)
				{
					o->LifeTime = 100;
					o->MaxTails = 0;
					o->m_bCreateTails = false;
				}
				else if (o->SubType == 44)
				{
					o->Scale = Scale;
					o->LifeTime = 15;
					o->MaxTails = 30;
					o->m_bCreateTails = true;
					o->Direction[2] = (float)(rand() % 2 + 2);
				}
				else if (o->SubType == 45 || o->SubType == 46)
				{
					Vector(0.2f, 0.2f, 1.0f, o->Light);
					o->MultiUse = rand() % 10;
					o->LifeTime = 30 + o->MultiUse;
					o->MaxTails = 15;
					o->Direction[0] = (float)(rand() % 3000);
					o->Scale = 30.f;
				}
				else if (o->SubType == 47)
				{
					Vector(0.7f, 0.7f, 1.0f, o->Light);
					o->MultiUse = rand() % 10;
					o->LifeTime = 30 + o->MultiUse;
					o->MaxTails = 15;
					o->Direction[0] = (float)(rand() % 3000);
					o->Scale = 30.f;
				}
				else
				{
					o->m_bCreateTails = false;
				}
				VectorCopy(TargetPosition, o->TargetPosition);
				break;
			case BITMAP_FLARE + 1:
				o->LifeTime = PKKey;
				o->PKKey = 0;
				o->MaxTails = MAX_TAILS;
				switch (o->Skill)
				{
				case 0:
					o->Scale = 20.f;
					Vector(0.5f, 0.5f, 0.5f, o->Light);
					break;
				case 1:
					o->Scale = 40.f;
					Vector(1.f, 0.5f, 0.f, o->Light);
					break;
				case 3:
					o->Scale = 20.f;
					VectorCopy(Target->Light, o->Light);
					break;
				}
				switch (o->SubType)
				{
				case 0:
					o->Velocity = 0.f;
					Vector(Scale * 1.5f, 0.f, 0.f, o->Direction);
					break;
				case 1:
					o->Velocity = 90.f;
					Vector(Scale * 1.5f, 0.f, 0.f, o->Direction);
					break;
				case 2:
					o->Velocity = 180.f;
					Vector(Scale * 1.5f, 0.f, 0.f, o->Direction);
					break;
				case 3:
					o->Velocity = 240.f;
					Vector(Scale * 1.5f, 0.f, 0.f, o->Direction);
					break;
				case 4:
				{
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_MINUS;
					o->LifeTime = 0;
					o->Scale = Scale;
					o->MaxTails = 10;
					Vector(0.f, 0.f, 0.f, o->Angle);
					Vector(1.f, 1.f, 1.f, o->Light);
					o->StartPosition[0] = (TargetPosition[0] - o->Position[0]) / o->MaxTails;
					o->StartPosition[1] = (TargetPosition[1] - o->Position[1]) / o->MaxTails;
					o->StartPosition[2] = (TargetPosition[2] - o->Position[2]) / o->MaxTails;

					AngleMatrix(o->Angle, Matrix);

					for (int i = 0; i < o->MaxTails; i++)
					{
						VectorAdd(o->Position, o->StartPosition, o->Position);
						CreateTail(o, Matrix);
					}
				}
				break;
				case 5:
					Vector(1.f, 1.f, 1.f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					o->RenderFace = RENDER_FACE_TWO;
					o->LifeTime = 50;
					o->MaxTails = 8;
					o->Velocity = 3.f;
					o->byOnlyOneRender = 2;
					break;
				case 6:
					Vector(1.f, 1.f, 1.f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					o->Scale = Scale;
					o->MaxTails = 16;
					o->Velocity = 5.f;
					break;
				case 7:
					Vector(1.f, 1.f, 1.f, o->Light);
					Vector(0.f, 0.f, 0.f, o->Direction);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					o->Scale = Scale;
					o->MaxTails = 16;
					o->Velocity = 10.f;
					o->TexType = BITMAP_FLARE;
					o->Direction[0] = 15.f;
					o->Position[0] = TargetPosition[0] + (float)cos((float)(rand() % 360)) * 40;
					o->Position[1] = TargetPosition[1] - (float)sin((float)(rand() % 360)) * 40;
					VectorCopy(o->Position, o->StartPosition);
					break;
				case 8:
				case 9:
					o->RenderFace = RENDER_FACE_TWO;
				case 10:
				case 11:
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					o->Scale = Scale;
					o->MaxTails = 20;
					o->LifeTime = 100;
					o->Velocity = 0.f;
					o->byOnlyOneRender = 1;
					o->MultiUse = SkillIndex;

					if (o->SubType == 10 || o->SubType == 11)
					{
						Vector(0.7f, 0.7f, 0.7f, o->Light);
						o->MaxTails = 10;
					}
					else
					{
						Vector(1.f, 1.f, 1.f, o->Light);
					}
					Vector(0.f, 0.f, 0.f, o->Direction);

					if (o->Target == NULL)
					{
						o->Live = false;
					}
					VectorCopy(o->Target->Position, o->Position);
					VectorCopy(o->Target->Angle, o->Angle);
					if (o->SubType == 8)
					{
						o->Position[2] = 300.f;
					}
					else if (o->SubType == 9)
					{
						o->Position[2] += (o->MultiUse);
					}
					break;

				case 12:
					Vector(0.6f, 0.2f, 0.8f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					o->Scale = Scale;
					o->MaxTails = 16;
					o->Velocity = 70.f;
					break;
				case 13:
					Vector(0.7f, 0.7f, 0.3f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					o->Scale = Scale;
					o->MaxTails = 16;
					o->Velocity = 70.f;
					break;
				case 14:
					Vector(1.0f, 1.0f, 1.0f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->Scale = Scale;
					o->MaxTails = 16;
					o->Velocity = 70.f;
					break;
				case 15:
					Vector(0.4f, 0.9f, 0.5f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->Scale = Scale;
					o->MaxTails = 16;
					o->Velocity = 70.f;
					break;
				case 16:
					o->RenderType = RENDER_TYPE_ALPHA_BLEND_OTHER;
					o->RenderFace = RENDER_FACE_TWO;
					o->LifeTime = 35;
					o->MaxTails = 8;
					o->Velocity = 7.f;
					o->byOnlyOneRender = 2;
					Vector(1.f, 0.5f, 0.3f, o->Light);
					break;
				case 17:
					Vector(1.0f, 1.0f, 1.0f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->Scale = Scale;
					o->MaxTails = 16;
					o->Velocity = 70.f;
					break;
				case 18:
				{
					if (vPriorColor)
					{
						VectorCopy(vPriorColor, o->Light);
					}
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->Scale = Scale;
					o->MaxTails = 7;
					o->Velocity = 70.f;
				}
				break;
				case 19:
				{
					Vector(0.5f, 0.5f, 1.0f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->Scale = Scale;
					o->MaxTails = 14;
					o->Velocity = 30.f;
					o->LifeTime = 50;
				}
				break;
				case 20:
				{
					Vector(0.5f, 0.5f, 1.0f, o->Light);
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					o->Scale = Scale;
					o->MaxTails = 14;
					o->Velocity = 30.f;
					o->LifeTime = 50;
				}
				break;
				}
				VectorCopy(TargetPosition, o->TargetPosition);
				break;
			case BITMAP_JOINT_FORCE:
				if (o->SubType == 0 || o->SubType == 10)
				{
					o->LifeTime = 20;
					o->m_bCreateTails = false;
					o->Scale = Scale;
					o->Velocity = 0.f;
					o->MaxTails = 18;
					o->NumTails = -1;

					Vector(0.f, -180.f, 0.f, p);
					VectorCopy(o->Position, o->TargetPosition);
					o->Angle[2] += (30.f);
					VectorCopy(o->Angle, o->Direction);

					AngleMatrix(o->Angle, Matrix);
					VectorRotate(p, Matrix, Position);
					VectorAdd(o->Position, Position, o->Position);
				}
				else if (o->SubType == 1)
				{
					o->Scale = Scale;
					o->MaxTails = 15;
					o->LifeTime = 30;
					o->Velocity = 0.f;
					o->byOnlyOneRender = 1;
					o->Weapon = 0;

					Vector(1.f, 1.f, 1.f, o->Light);
					Vector(0.f, 0.f, 0.f, o->Direction);

					if (o->Target == NULL)
					{
						o->Live = false;
					}
					VectorCopy(o->Target->Position, o->Position);
					VectorCopy(o->Target->Angle, o->Angle);
				}
				else if (o->SubType >= 2 && o->SubType <= 6)
				{
					o->LifeTime = 20;
					o->Scale = Scale;
					o->Velocity = 8.f;
					o->Direction[0] = 3.5f;
					o->Direction[2] = 1.f;
					o->MaxTails = 12;
					o->NumTails = -1;
					o->MultiUse = 5;
					if (o->SubType == 3)
					{
						o->TexType = BITMAP_FLARE;
						o->MultiUse = 10;
						o->Velocity = 10.f;
						o->Direction[2] = 2.f;
						o->m_byReverseUV = 0;
						o->Direction[0] = 10.5f;
					}
					else if (o->SubType == 4)
					{
						o->LifeTime = 20;
						o->MaxTails = 13;
						o->TexType = BITMAP_HOLE;
						o->Direction[0] = 15.5f;
						o->Direction[2] = 3.f;
						o->MultiUse = 10;
					}
					else if (o->SubType == 5)
					{
						o->TexType = BITMAP_LAVA;
					}
					else if (o->SubType == 6)
					{
						o->TexType = BITMAP_LAVA;
						o->Velocity = 20.f;
						o->LifeTime = 16;
					}
					else
					{
						o->Position[2] += (10.f);
						o->TexType = BITMAP_INFERNO;
						o->LifeTime = 15;
						o->MultiUse = 5;
						o->Direction[0] = 5.f;
						o->Direction[2] = 5.f;
					}
					Vector(0.f, 0.f, o->Angle[2], o->HeadAngle);
					VectorCopy(o->Position, o->StartPosition);
				}
				else if (o->SubType == 7)
				{
					o->Scale = Scale;
					o->Velocity = 8.f;
					o->Direction[0] = 3.5f;
					o->Direction[2] = 1.f;
					o->MaxTails = 13;
					o->NumTails = -1;
					o->MultiUse = 5;

					o->TexType = BITMAP_INFERNO;
					o->Velocity = 10.f;
					o->LifeTime = 20;
				}
				else if (o->SubType == 8)
				{
					o->LifeTime = 20;
					o->m_bCreateTails = false;
					o->Scale = Scale;
					o->Velocity = 0.f;
					o->MaxTails = 18;
					o->NumTails = -1;

					Vector(0.f, -180.f, 0.f, p);
					VectorCopy(o->Position, o->TargetPosition);
					o->Angle[2] += (30.f);
					VectorCopy(o->Angle, o->Direction);

					AngleMatrix(o->Angle, Matrix);
					VectorRotate(p, Matrix, Position);
					VectorAdd(o->Position, Position, o->Position);
				}
				else if (o->SubType == 20)
				{
					o->Scale = Scale;
					o->Velocity = 8.f;
					o->Direction[0] = 3.5f;
					o->Direction[2] = 1.f;
					o->MaxTails = 15;
					o->NumTails = -1;
					o->MultiUse = 5;

					o->TexType = BITMAP_INFERNO;
					o->Velocity = 10.f;
					o->LifeTime = 20;
				}
				break;
			case BITMAP_LIGHT:
				o->m_bCreateTails = false;
				if (o->SubType == 0)
				{
					o->LifeTime = 20;
					o->MaxTails = 30;
					o->Scale = Scale;
					o->Velocity = rand() % 10 + 10.f;
					Vector(-(float)(rand() % 40) + 30.f, 0.f, (float)(rand() % 360), o->Angle);
					Vector(0.f, 0.f, 0.f, o->Direction);
					Vector(0.1f, 0.5f, 1.f, o->Light);
					VectorCopy(o->Position, o->StartPosition);
				}
				else if (o->SubType == 1)
				{
					o->LifeTime = 10;
					o->MaxTails = 20;
					o->Scale = Scale;
					o->Skill = rand() % 5;
					o->Velocity = rand() % 5 + 1.f;
					Vector(30.f, 0.f, (float)(rand() % 360), o->Angle);
					Vector(0.f, 0.f, 0.f, o->Direction);
					Vector(1.f, 0.8f, 0.6f, o->Light);
					VectorCopy(o->Position, o->StartPosition);
				}
				break;
			case BITMAP_PIERCING:
				o->m_bCreateTails = false;
				if (o->SubType == 0 || o->SubType == 1)
				{
					o->LifeTime = 10;
					if (o->SubType == 1) o->bTileMapping = TRUE;
					o->MaxTails = 30;
					o->Scale = Scale;
					o->Velocity = 20.f;
					Vector(-90.f, 0.f, Angle[2], o->Angle);
					Vector(0.f, 0.f, 0.f, o->Direction);
					if (rand() % 2 == 0)
						Vector(1.f, 0.8f, 0.6f, o->Light);
					else
						Vector(1.f, 1.f, 1.f, o->Light);
					VectorCopy(o->Position, o->StartPosition);
				}
				break;
			case BITMAP_FLARE_FORCE:
				o->LifeTime = 20;
				o->m_bCreateTails = false;
				o->MaxTails = 30;
				o->Scale = Scale;
				o->MultiUse = 1;
				o->Velocity = -3.f;
				o->Position[2] += (150.f);
				Vector(0.f, 0.f, 0.f, o->Direction);
				Vector(0.f, 0.f, 0.f, o->TargetPosition);
				Vector(1.f, 0.8f, 1.f, o->Light);
				VectorCopy(o->Position, o->StartPosition);
				o->Weapon = 0;

				if (o->SubType >= 1 && o->SubType <= 4 || (o->SubType >= 11 && o->SubType <= 13))
				{
					o->TexType = BITMAP_JOINT_THUNDER;
					o->Velocity = -3.f;
					o->TargetPosition[0] = 80.f;
					o->TargetPosition[1] = 180.f;
					o->Weapon = rand() % 3 + 2;
					if (o->SubType == 2 || o->SubType == 4 || (o->SubType >= 11 && o->SubType <= 13))
					{
						switch (o->SubType)
						{
						case 11: Vector(0.7f, 1.0f, 0.7f, o->Light); break;
						case 12: Vector(1.0f, 0.6f, 0.6f, o->Light); break;
						case 13: Vector(0.7f, 0.7f, 1.0f, o->Light); break;
						}
						o->TargetPosition[1] = -180.f;
					}
					if (o->SubType == 3 || o->SubType == 4) o->Weapon = 0;
					o->LifeTime += (o->Weapon);
					AngleMatrix(o->TargetPosition, Matrix);
					Vector(0.f, 0.f, o->TargetPosition[0], p);
					VectorRotate(p, Matrix, Position);
					VectorAdd(o->StartPosition, Position, o->Position);
				}
				else if (o->SubType != 0)
				{
					o->LifeTime = 15;
					o->Skill = 0;
					o->MaxTails = 1;
					o->Weapon = 30;
					o->MultiUse = SkillIndex;
					o->Velocity = 0.f;
					o->TargetPosition[0] = 30.f;
					o->TargetPosition[2] = (float)(o->SubType * 90);
					Vector(1.f, 0.8f, 1.f, o->Light);
					Vector(0.f, -4.f, 0.f, o->Direction);
					VectorCopy(o->Position, o->StartPosition);
					if (o->PKKey != -1) o->Direction[1] = 0.f;
				}
				if (o->SubType >= 5 && o->SubType <= 7)
					o->TexType = BITMAP_FIRECRACKER;
				else if (o->SubType == 0)
					o->TexType = BITMAP_JOINT_THUNDER;
				break;
			case BITMAP_FLASH:
				if (o->SubType <= 3 || o->SubType == 5)
				{
					o->MaxTails = 10;
					o->LifeTime = 40;
					o->Velocity = 70.f;
					o->Scale = Scale;
					o->m_byReverseUV = rand() % 2;
					o->MultiUse = 150;
					o->PKKey = 0;
					if (o->SubType == 2)
					{
						o->Velocity = 30.f;
						o->MultiUse = 300;
						o->TexType = BITMAP_FLARE_FORCE;
					}
					else if (o->SubType == 3)
					{
						o->Velocity = 30.f;
						o->MultiUse = 300;
						o->TexType = BITMAP_FLARE_BLUE;
					}
					if (o->SubType == 5)
					{
						o->TexType = BITMAP_FLARE;
						o->MaxTails = 15;
						o->Velocity = rand() % 20 + 10.f;
						o->m_byReverseUV = 2;
					}
					else
					{
						Vector(90.f, 0.f, 0.f, o->Angle);
					}
					VectorCopy(o->Angle, o->HeadAngle);
				}
				else if (o->SubType == 4)
				{
					o->Scale = Scale;
					o->MaxTails = 20;
					o->LifeTime = 30;
					o->Velocity = 0.f;
					o->byOnlyOneRender = 1;
					o->Weapon = 0;
					o->TexType = BITMAP_FLARE_BLUE;
					Vector(1.f, 1.f, 1.f, o->Light);
					Vector(0.f, 0.f, 0.f, o->Direction);
					if (o->Target == NULL) o->Live = false;
					VectorCopy(o->Target->Position, o->Position);
					VectorCopy(o->Target->Angle, o->Angle);
				}
				else if (o->SubType == 6)
				{
					o->Scale = Scale;
					o->MaxTails = 30;
					o->LifeTime = 25;
					o->Weapon = (int)o->LifeTime;
					o->Velocity = (float)(70 + rand() % 3) * Q_PI / 180;
					Vector(0.8f, 0.8f, 1.0f, o->Light);
					Vector(0.f, -(40.f + (float)(rand() % 4)), sinf(o->Velocity) * 10.f, o->Direction);
					o->Position[1] -= (20.f);
					o->Position[2] += (130.f);
					VectorCopy(o->Position, o->StartPosition);
					VectorCopy(Angle, o->Angle);
					AngleMatrix(o->Angle, Matrix);
					o->m_bCreateTails = false;
					o->m_byReverseUV = 3;
					CreateTailAxis(o, Matrix, 1);
					o->NumTails = 0;
				}
				else if (o->SubType == 7)
				{
					o->m_bCreateTails = false;
					o->LifeTime = 0;
					for (int i = 0; i < 3; ++i)
					{
						vec3_t Pos;
						AngleMatrix(o->Angle, Matrix);
						Vector((i - 1) * 100, -50.f, 0.f, Pos);
						VectorRotate(Pos, Matrix, Position);
						VectorAdd(Position, o->Position, Pos);
						CreateJoint(BITMAP_FLASH, Pos, Pos, o->Angle, 6, NULL, 40.f);
					}
				}
				break;
			case BITMAP_DRAIN_LIFE_GHOST:
				if (o->SubType == 0)
				{
					o->RenderType = RENDER_TYPE_ALPHA_BLEND;
					if (rand() % 2 == 0) o->Angle[2] += (90.f);
					else o->Angle[2] -= (90.f);
					VectorCopy(TargetPosition, o->TargetPosition);
					o->Angle[0] += ((float)((rand() % 100) - 50));
					o->Angle[1] += ((float)((rand() % 100) - 50));
					o->Angle[2] += ((float)((rand() % 100) - 50));
					o->Velocity = (float)(1 + ((float)(rand() % 10) * 0.2f));
					o->LifeTime = (float)(30 + (rand() % 20 - 10));
					o->Scale = Scale + (float)((rand() % 60 - 30));
					o->MaxTails = (float)(20 + (rand() % 10 - 5));
				}
				break;
			case BITMAP_PIN_LIGHT:
				o->Scale = Scale;
				o->Velocity = (float)(rand() % 60 + 15);
				o->LifeTime = rand() % 3 + 1;
				o->MaxTails = 5;
				break;
			case BITMAP_FORCEPILLAR:
				o->RenderType = RENDER_TYPE_ALPHA_BLEND;
				o->RenderFace = RENDER_FACE_TWO;
				o->Scale = Scale;
				o->LifeTime = 7;
				o->MaxTails = 5;
				o->m_bCreateTails = true;
				Vector(0.95f, 0.72f, 0.48f, o->Light);
				break;
			case BITMAP_SWORDEFF:
				o->RenderType = RENDER_TYPE_ALPHA_BLEND;
				o->RenderFace = RENDER_FACE_TWO;
				o->Scale = Scale;
				o->LifeTime = 10;
				o->MaxTails = 50;
				o->m_bCreateTails = true;
				Vector(0.6f, 0.6f, 1.0f, o->Light);
				break;
			case BITMAP_GROUND_WIND:
				o->RenderType = RENDER_TYPE_ALPHA_BLEND;
				o->RenderFace = RENDER_FACE_TWO;
				o->Scale = Scale;
				o->LifeTime = 10;
				o->MaxTails = 8;
				o->m_bCreateTails = true;
				Vector(0.7f, 0.7f, 1.0f, o->Light);
				break;
			case BITMAP_LAVA:
				o->RenderType = RENDER_TYPE_ALPHA_BLEND;
				o->RenderFace = RENDER_FACE_TWO;
				o->Scale = Scale;
				o->LifeTime = 10;
				o->MaxTails = 10;
				o->m_bCreateTails = true;
				Vector(1.0f, 1.0f, 1.0f, o->Light);
				o->Velocity = gmClientModels->GetModel(o->Target->Type)->Actions[o->Target->CurrentAction].PlaySpeed;
				break;
			case BITMAP_SWORDEFFOR2_BLUR:
				o->Scale = Scale;
				o->RenderType = 1;
				o->RenderFace = 2;
				o->LifeTime = 9;
				o->Target->Velocity = 1.5;
				o->MaxTails = 4;
				o->Target->AnimationFrame = 0.0;
				o->Target->PriorAnimationFrame = 0.0;
				o->m_sTargetIndex = (int)o->LifeTime;
				o->m_bCreateTails = false;
				o->TargetPosition[0] = Position[0];
				o->TargetPosition[1] = Position[1];
				o->TargetPosition[2] = Position[2];
				o->Target = Target;
				break;
			}

			// Seed the spirit at its cast position. The barrier starts on its orbit.
			if (bCreateStartTail && o->Type == BITMAP_JOINT_SPIRIT && HasTimedRibbon(o))
				s_Ribbons[i].Update(o->Tails, o->MaxTails, nullptr, 0.);

			if (o->MaxTails > MAX_TAILS)
				o->MaxTails = MAX_TAILS;

			o->life_time_work = standlimit((int)o->LifeTime);
			if (i + 1 > g_JointActiveEnd)
			{
				g_JointActiveEnd = i + 1;
			}
			g_JointSearchStart = (i + 1) % MAX_JOINTS;
			return;
		}
	}
    JointUpdateProfile::Allocation(MAX_JOINTS, false, searchStart);
}

void DeleteJoint(int Type, OBJECT* Target, int SubType)
{
	for (int i = 0; i < g_JointActiveEnd; i++)
	{
		JOINT* o = &Joints[i];
		if (Target == NULL)
		{
			if (o->Live && o->Type == Type)
			{
				if (SubType == -1 || o->SubType == SubType)
					o->Live = false;
			}
		}
		else if (o->Live && o->Type == Type && o->Target == Target)
		{
			if (SubType == -1 || o->SubType == SubType)
				o->Live = false;
		}
	}
}

bool SearchJoint(int Type, OBJECT* Target, int SubType)
{
	for (int i = 0; i < g_JointActiveEnd; i++)
	{
		JOINT* o = &Joints[i];
		if (o->Live && o->Type == Type && o->Target == Target)
		{
			if (SubType == -1 || o->SubType == SubType)
				return true;
		}
	}
	return false;
}

void CreateTailAxis(JOINT* o, float Matrix[3][4], BYTE axis)
{
	o->NumTails++;
	if (o->NumTails > o->MaxTails - 1) o->NumTails = o->MaxTails - 1;
	JointTailHistory::Shift(o->Tails,o->NumTails);
	vec3_t Position, p;
	if (axis == 0)
	{
		Vector(-o->Scale * 0.5f, 0.f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][0]);
		Vector(o->Scale * 0.5f, 0.f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][1]);
		Vector(0.f, 0.f, -o->Scale * 0.5f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][2]);
		Vector(0.f, 0.f, o->Scale * 0.5f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][3]);
	}
	else
	{
		Vector(-o->Scale * 0.5f, 0.f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][0]);
		Vector(o->Scale * 0.5f, 0.f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][1]);
		Vector(0.f, -o->Scale * 0.5f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][2]);
		Vector(0.f, o->Scale * 0.5f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][3]);
	}
}

void CreateTailAxis(JOINT* o, float Matrix[3][4], float ScaleX, float ScaleY, BYTE axis)
{
	o->NumTails++;
	if (o->NumTails > o->MaxTails - 1) o->NumTails = o->MaxTails - 1;
	JointTailHistory::Shift(o->Tails,o->NumTails);
	vec3_t Position, p;
	if (axis == 0)
	{
		Vector(-ScaleX * 0.5f, 0.f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][0]);
		Vector(ScaleX * 0.5f, 0.f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][1]);
		Vector(0.f, 0.f, -ScaleY * 0.5f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][2]);
		Vector(0.f, 0.f, ScaleY * 0.5f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][3]);
	}
	else
	{
		Vector(-ScaleX * 0.5f, 0.f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][0]);
		Vector(ScaleX * 0.5f, 0.f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][1]);
		Vector(0.f, -ScaleY * 0.5f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][2]);
		Vector(0.f, ScaleY * 0.5f, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		VectorAdd(o->Position, p, o->Tails[0][3]);
	}
}

void CreateTail(JOINT* o, float Matrix[3][4], bool Blur)
{
	o->NumTails++;
	if (o->NumTails > o->MaxTails - 1) o->NumTails = o->MaxTails - 1;
	JointTailHistory::Shift(o->Tails,o->NumTails);
	vec3_t Position, p;
	Vector(-o->Scale * 0.5f, 0.f, 0.f, Position);
	VectorRotate(Position, Matrix, p);
	VectorAdd(o->Position, p, o->Tails[0][0]);
	Vector(o->Scale * 0.5f, 0.f, 0.f, Position);
	VectorRotate(Position, Matrix, p);
	VectorAdd(o->Position, p, o->Tails[0][1]);
	Vector(0.f, 0.f, -o->Scale * 0.5f, Position);
	VectorRotate(Position, Matrix, p);
	VectorAdd(o->Position, p, o->Tails[0][2]);
	Vector(0.f, 0.f, o->Scale * 0.5f, Position);
	VectorRotate(Position, Matrix, p);
	VectorAdd(o->Position, p, o->Tails[0][3]);
}

void CreateTail(JOINT* o, float Matrix[3][4], float ScaleX, float ScaleY)
{
	o->NumTails++;
	if (o->NumTails > o->MaxTails - 1) o->NumTails = o->MaxTails - 1;
	JointTailHistory::Shift(o->Tails,o->NumTails);
	vec3_t Position, p;
	Vector(-ScaleX * 0.5f, 0.f, 0.f, Position);
	VectorRotate(Position, Matrix, p);
	VectorAdd(o->Position, p, o->Tails[0][0]);
	Vector(ScaleX * 0.5f, 0.f, 0.f, Position);
	VectorRotate(Position, Matrix, p);
	VectorAdd(o->Position, p, o->Tails[0][1]);
	Vector(0.f, 0.f, -ScaleY * 0.5f, Position);
	VectorRotate(Position, Matrix, p);
	VectorAdd(o->Position, p, o->Tails[0][2]);
	Vector(0.f, 0.f, ScaleY * 0.5f, Position);
	VectorRotate(Position, Matrix, p);
	VectorAdd(o->Position, p, o->Tails[0][3]);
}

void MoveJoint(JOINT* o, int iIndex)
{
	float Height;
	vec3_t Light;
	float Luminosity;
	vec3_t Position, p;

	float Distance;
	float Matrix[3][4];
	float dx = o->Position[0] - o->TargetPosition[0];
	float dy = o->Position[1] - o->TargetPosition[1];

	if ((o->Type != BITMAP_JOINT_FORCE || o->SubType)
		&& (o->Type != BITMAP_JOINT_THUNDER || o->SubType != 15)
		&& o->Type != BITMAP_LIGHT
		&& o->Type != BITMAP_PIERCING
		&& o->Type != BITMAP_FLARE_FORCE
		&& (o->Type != BITMAP_FLARE && o->Type != BITMAP_FLARE_BLUE || o->SubType != 1)
		&& (o->Type != MODEL_SPEARSKILL || o->SubType != 5 && o->SubType != 6 && o->SubType != 7 && o->SubType != 8)
		&& (o->Type != BITMAP_FLARE || o->SubType != 42)
		&& (o->Type != BITMAP_FLASH || o->SubType != 6))
	{
		AngleMatrix(o->Angle, Matrix);

		if (o->Velocity != 0.0f)
		{
			Vector(0.f, -(o->Velocity), 0.f, p);
			VectorRotate(p, Matrix, Position);

			if ((o->Type == BITMAP_JOINT_FORCE && o->SubType >= 2 && o->SubType <= 6) || (o->Type == BITMAP_FLARE && o->SubType == 7))
			{
				VectorAdd(o->Position, Position, o->Position);
			}
			else
			{
				interpolatesum2(o->Position, Position, o->Position);
			}
		}
	}

	switch (o->Type)
	{
	case BITMAP_JOINT_LASER:
		VectorCopy(o->Target->Position, o->TargetPosition);
		o->TargetPosition[2] += (130.f);
		Distance = sqrtf(dx * dx + dy * dy);
		MoveHumming(o->Position, o->Angle, o->TargetPosition, 3000.f / Distance);

		if (!o->Collision && Distance <= o->Velocity * 2.f)
		{
			o->Collision = true;
			o->LifeTime = 5;
			o->life_time_work = standlimit(5);
		}
		Luminosity = o->LifeTime._runvalue * 0.1f;
		Vector(Luminosity, Luminosity, Luminosity, o->Light);
		Luminosity = -(float)(rand() % 4 + 4) * 0.01f;
		Vector(Luminosity, Luminosity, Luminosity, Light);
		AddTerrainLight(o->Position[0], o->Position[1], Light, 4, PrimaryTerrainLight);
		break;
	case BITMAP_SCOLPION_TAIL:
		VectorCopy(o->Target->EyeLeft, o->Position);
		if (!o->Target->Live)
		{
			o->Live = false;
			return;
		}
		break;
    case BITMAP_JOINT_FORCE:
        if (o->SubType == 10 || o->SubType == 8)
        {
            Vector(0.f, -145.f, 0.f, p);

            for (int j = 0; j < 8; ++j)
            {
                if ((int)o->NumTails < o->MaxTails - 1)
                {
                    VectorCopy(o->Position, Light);
                    AngleMatrix(o->Direction, Matrix);
                    VectorRotate(p, Matrix, Position);
                    VectorAdd(o->TargetPosition, Position, o->Position);
                    AngleMatrix(o->Angle, Matrix);
                    CreateTail(o, Matrix);

                    // Fixed angle per stored tail segment; time scaling would shrink the arc at high FPS.
                    o->Direction[2] -= 11.f;
                    if (o->SubType == 10)
                    {
                        if (gsteady_clock->rand_calc_check(2))
                        {
                            CreateParticleFpsChecked(BITMAP_FIRE, o->Position, o->Angle, o->Light, 0);
                        }

                        CreateJointFpsChecked(BITMAP_JOINT_THUNDER, Light, o->Position, o->Angle, 3, NULL, rand() % 10 + 5.f, 5, 10);
                        CreateJointFpsChecked(BITMAP_JOINT_THUNDER, Light, o->Position, o->Angle, 3, NULL, rand() % 8 + 4.f, 5, 10);
                    }
                    else
                        if (o->SubType == 8)
                        {
                            CreateJointFpsChecked(BITMAP_JOINT_THUNDER, o->Position, o->Position, o->Angle, 3, NULL, rand() % 10 + 5.f, 5, 10);
                            CreateJointFpsChecked(BITMAP_JOINT_THUNDER, o->Position, o->Position, o->Angle, 3, NULL, rand() % 8 + 4.f, 5, 10);
                        }
                }
                if (o->SubType == 10)
                {
                    if (o->Target == &Hero->Object && o->LifeTime > 18)
                    {
                        if ((j % 5) == 0)
                        {
                            if (battleCastle::IsBattleCastleStart())
                            {
                                DWORD att = TERRAIN_ATTRIBUTE(o->Position[0], o->Position[1]);
                                if ((att & TW_NOATTACKZONE) == TW_NOATTACKZONE)
                                {
                                    o->Velocity = 0.f;
                                    o->LifeTime *= timepow(1.f / 5.f);
                                    break;
                                }
                            }
                            AttackCharacterRange(o->Skill, o->Position, 225.f, o->Weapon, o->PKKey);
                        }
                    }
                }
            }
            if (o->SubType == 10)
            {
                if (o->m_bySkillSerialNum == 0)
                {
                    if (o->LifeTime < 10)
                        Luminosity = o->Light[0] / 1.5f;
                    else
                        Luminosity = (float)o->LifeTime._runvalue / 30.f;
                    Vector(Luminosity, Luminosity, Luminosity, o->Light);
                }
                else
                {
                    if (o->LifeTime < 10)
                    {
                        o->Light[0] = o->Light[0] / 1.5f;
                        o->Light[1] = o->Light[1] / 1.5f;
                        o->Light[2] = o->Light[2] / 1.5f;
                    }
                }
            }
        }
        else
            if (o->SubType == 0)
            {
                Vector(0.f, -145.f, 0.f, p);

                for (int j = 0; j < 8; ++j)
                {
                    if ((int)o->NumTails < o->MaxTails - 1)
                    {
                        VectorCopy(o->Position, Light);
                        AngleMatrix(o->Direction, Matrix);
                        VectorRotate(p, Matrix, Position);
                        VectorAdd(o->TargetPosition, Position, o->Position);
                        AngleMatrix(o->Angle, Matrix);
                        CreateTail(o, Matrix);

                        // Fixed angle per stored tail segment; time scaling would shrink the arc at high FPS.
                        o->Direction[2] -= 11.f;
                        if (o->SubType == 0)
                        {
                            if (gsteady_clock->rand_calc_check(2))
                            {
                                CreateParticle(BITMAP_FIRE, o->Position, o->Angle, o->Light, 0);
                            }

                            CreateJointFpsChecked(BITMAP_JOINT_THUNDER, Light, o->Position, o->Angle, 3, NULL, rand() % 10 + 5.f, 5, 10); //  전기
                            CreateJointFpsChecked(BITMAP_JOINT_THUNDER, Light, o->Position, o->Angle, 3, NULL, rand() % 8 + 4.f, 5, 10); //  전기
                        }
                    }
                    if (o->SubType == 0)
                    {
#ifndef SV_RANGE_ATTACK_CHECK
                        if (o->Target == &Hero->Object && o->LifeTime > 18)
                        {
                            if ((j % 5) == 0)
                            {
                                if (battleCastle::IsBattleCastleStart())
                                {
                                    DWORD att = TERRAIN_ATTRIBUTE(o->Position[0], o->Position[1]);
                                    if ((att & TW_NOATTACKZONE) == TW_NOATTACKZONE)
                                    {
                                        o->Velocity = 0.f;
                                        o->LifeTime *= timepow(1.f / 5.f);
                                        break;
                                    }
                                }
                                AttackCharacterRange(o->Skill, o->Position, 150.f, o->Weapon, o->PKKey);
                            }
                        }
#endif // SV_RANGE_ATTACK_CHECK
                    }
                }
                if (o->LifeTime < 10)
                    Luminosity = o->Light[0] / 1.5f;
                else
                    Luminosity = (float)o->LifeTime._runvalue / 30.f;
                Vector(Luminosity, Luminosity, Luminosity, o->Light);
            }

        break;

	case BITMAP_JOINT_ENERGY:
		switch (o->SubType)
		{
		case 2:
		case 3:
		case 4:
		case 5:
		case 8:
		case 10:
		case 11:
		case 14:
		case 15:
		case 17:
		case 18:
		case 19:
		case 20:
		case 21:
		case 26:
		case 27:
		case 28:
		case 29:
		case 30:
		case 31:
		case 32:
		case 33:
		case 22:
		case 23:
		case 24:
		case 25:
		case 47:
		case 48:
		case 49:
		case 50:
		case 51:
		case 52:
		case 53:
		case 54:
		case 55:
		case 56:
		case 57:
			if (!o->Target->Live)
			{
				o->Live = false;
				return;
			}
			switch (o->SubType)
			{
			case 2:
			case 4:
			case 5:
			case 8:
			case 10:
			case 14:
			case 17:
			case 18:
			case 28:
			case 22:
			case 24:
				VectorCopy(o->Target->EyeLeft, o->Position);
				if (o->SubType == 8)
					o->Scale += timefac(10.1f);
				break;
			case 20:
			case 30:
				VectorCopy(o->Target->EyeLeft2, o->Position);
				break;
			case 26:
			case 32:
				VectorCopy(o->Target->EyeLeft3, o->Position);
				break;
			case 3:
			case 11:
			case 15:
			case 19:
			case 29:
			case 23:
			case 25:
			case 47:
				VectorCopy(o->Target->EyeRight, o->Position);
				break;
			case 21:
			case 31:
				VectorCopy(o->Target->EyeRight2, o->Position);
				break;
			case 54:
				switch (o->PKKey)
				{
				case 0: VectorCopy(o->Target->EyeRight2, o->Position); break;
				case 1: VectorCopy(o->Target->EyeLeft2, o->Position); break;
				case 2: VectorCopy(o->Target->EyeRight3, o->Position); break;
				case 3: VectorCopy(o->Target->EyeLeft3, o->Position); break;
				}
				break;
			case 27:
			case 33:
				VectorCopy(o->Target->EyeRight3, o->Position);
				break;
			case 55: VectorCopy(o->Target->EyeLeft, o->Position); break;
			case 56: VectorCopy(o->Target->EyeRight, o->Position); break;
			case 57:
			{
				BMD* pModel = gmClientModels->GetModel(o->Target->Type);
				if (pModel)
				{
					pModel->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
					pModel->TransformByObjectBone(o->Position, o->Target, o->PKKey);
				}
			}
			break;
			case 48:
			{
				BMD* pModel = gmClientModels->GetModel(o->Target->Type);
				if (pModel)
				{
					pModel->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
					pModel->TransformByObjectBone(o->Position, o->Target, 24);
				}
			}
			break;
			case 49:
			{
				BMD* pModel = gmClientModels->GetModel(o->Target->Type);
				if (pModel)
				{
					pModel->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
					pModel->TransformByObjectBone(o->Position, o->Target, 28);
				}
			}
			break;
			case 50:
			{
				BMD* pModel = gmClientModels->GetModel(o->Target->Type);
				if (pModel)
				{
					pModel->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
					pModel->TransformByObjectBone(o->Position, o->Target, 32);
				}
			}
			break;
			case 51:
			{
				BMD* pModel = gmClientModels->GetModel(o->Target->Type);
				if (pModel)
				{
					pModel->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
					pModel->TransformByObjectBone(o->Position, o->Target, 44);
				}
			}
			break;
			case 52:
			{
				BMD* pModel = gmClientModels->GetModel(o->Target->Type);
				if (pModel)
				{
					pModel->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
					pModel->TransformByObjectBone(o->Position, o->Target, 48);
				}
			}
			break;
			case 53:
			{
				BMD* pModel = gmClientModels->GetModel(o->Target->Type);
				if (pModel)
				{
					pModel->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
					pModel->TransformByObjectBone(o->Position, o->Target, 52);
				}
			}
			break;
			}
			switch (o->SubType)
			{
			case 2:
			case 3:
				Luminosity = sinf(WorldTime * 0.002f) * 0.3f + 0.8f;
				Vector(Luminosity * 0.5f, Luminosity * 0.1f, Luminosity, Light);
				VectorMul(Light, o->Light, Light);
				CreateParticleSync(BITMAP_LIGHTNING + 1, o->Position, o->Angle, Light, 0, 1.0, NULL);
				break;
			case 14:
			case 15:
				Luminosity = sinf(WorldTime * 0.002f) * 0.3f + 0.8f;
				Vector(Luminosity, Luminosity * 0.1f, Luminosity * 0.1f, Light);
				CreateParticleSync(BITMAP_LIGHTNING + 1, o->Position, o->Angle, Light, 4, 1.0, NULL);
				break;
			case 22:
			case 23:
				Luminosity = sinf(WorldTime * 0.002f) * 0.2f + 0.8f;
				Vector(Luminosity, Luminosity, Luminosity, Light);
				VectorMul(Light, o->Light, Light);
				CreateParticleSync(BITMAP_LIGHTNING + 1, o->Position, o->Angle, Light, 4, 1.0, NULL);
				break;
			case 24:
			case 25:
				Luminosity = sinf(WorldTime * 0.002f) * 0.1f + 0.2f;
				Vector(Luminosity, Luminosity, Luminosity, Light);
				VectorMul(Light, o->Light, Light);
				CreateSprite(BITMAP_FLARE + 1, o->Position, Luminosity, Light, o->Target);
				break;
			case 54:
				Luminosity = sinf(WorldTime * 0.002f) * 0.1f;
				Vector(Luminosity, Luminosity, Luminosity, Light);
				VectorMul(Light, o->Light, Light);
				CreateSprite(BITMAP_BLUR, o->Position, Luminosity, Light, o->Target);
				break;
			}
			break;
		case 0:
		case 1:
		case 6:
		case 9:
		case 12:
		case 13:
		case 16:
		case 44:
		case 45:
		case 46:
		{
			if (o->LifeTime >= 100 && o->SubType != 44)
			{
				if (o->SubType == 0 || o->SubType == 45)
				{
					o->Angle[2] += (timefac(10.f));
					o->Position[2] += (timefac(6.f));
				}
				else if (o->SubType == 12)
				{
					o->Angle[2] += (timefac(15.f));
					o->Position[0] += timefac((int)o->MultiUse * (rand() % 5));
					o->Position[1] += timefac((int)o->MultiUse * (rand() % 5));
					o->Position[2] += (timefac(6.f));
				}
				else if (o->SubType == 16 || o->SubType == 46)
				{
					o->Angle[2] -= timefac(o->MultiUse * 20.f);
					o->Position[0] += timefac(o->MultiUse * (rand() % 5 + 3));
					o->Position[1] += timefac(o->MultiUse * (rand() % 5 + 3));
					o->Position[2] += (timefac(8.f));
				}
				else if (o->SubType == 13)
				{
					o->Angle[2] -= timefac(20.f);
					o->Position[0] += timefac((int)o->MultiUse * rand() % 5);
					o->Position[1] += timefac((int)o->MultiUse * rand() % 5);
					o->Position[2] += timefac(6.f);
				}
				else if (o->SubType == 44)
				{
					o->Angle[2] -= (timefac(20.f));
					o->Position[0] += timefac((int)o->MultiUse * rand() % 5 + cosf(Q_PI / (float)(rand() % 180) * 20.0f));
					o->Position[1] += timefac((int)o->MultiUse * rand() % 5 + sinf(Q_PI / (float)(rand() % 180) * 20.0f));
					o->Position[2] += timefac(6.f);
				}
				else
				{
					o->Angle[2] -= timefac(10.f);
					o->Position[2] += timefac(5.f);
				}
			}
			else if (o->SubType == 44 && o->LifeTime <= 120 && o->LifeTime >= 10)
			{
				if (o->LifeTime >= 20)
				{
					o->Velocity += timefac(10.f);
					if (o->Velocity >= 20.f) o->Velocity = 20.f;
					VectorCopy(o->Target->Position, o->TargetPosition);
					o->TargetPosition[2] += 120.f;
					Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, o->Velocity);
				}
				else
				{
					o->Velocity += timefac(12.f);
					if (o->Velocity >= 20.f) o->Velocity = 20.f;
					o->Position[0] += timefac(cosf(Q_PI / (float)(rand() % 180 + 150)));
					o->Position[1] += timefac(sinf(Q_PI / (float)(rand() % 180 + 150)));
					Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, o->Velocity);
				}
			}
			else
			{
				if (o->SubType == 12 || o->SubType == 13 || o->SubType == 16 || o->SubType == 46)
				{
					o->Velocity += timefac(7.f);
					if (o->Velocity >= 40.f) o->Velocity = 40.f;
				}
				else
				{
					o->Velocity += timefac(5.f);
					if (o->Velocity >= 30.f) o->Velocity = 30.f;
				}

				float fOldAngle = o->Angle[2];
				if (o->SubType == 6 || o->SubType == 9)
				{
					VectorCopy(o->TargetPosition, Position);
					Distance = MoveHumming(o->Position, o->Angle, Position, o->Velocity);
				}
				else if (o->SubType == 7)
				{
					o->Position[2] += timefac(o->Velocity);
				}
				else if (o->SubType == 44)
				{
					VectorCopy(o->Target->Position, o->TargetPosition);
					o->TargetPosition[2] += (120.f);
					Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, o->Velocity);
				}
				else
				{
					VectorCopy(o->Target->Position, o->TargetPosition);
					o->TargetPosition[2] += (120.f);
					Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, o->Velocity);
				}
				if (Distance <= 35.f)
				{
					o->Live = false;
					CreateParticleFpsChecked(BITMAP_LIGHTNING + 1, o->Position, o->Angle, o->Light, 1);
					PlayBuffer(SOUND_GET_ENERGY);
				}
				else if (Distance <= 70.0f && fabs(fOldAngle - o->Angle[2]) > 20.0f)
				{
					if (o->Velocity >= 20.f)
						o->Velocity -= timefac(10.f);
				}
			}
			Luminosity = (float)(rand() % 4 + 8) * 0.03f;
			Vector(Luminosity * 0.4f, Luminosity, Luminosity * 0.8f, Light);
			AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);

			if (o->SubType == 6 || o->SubType == 9)
				CreateParticleFpsChecked(BITMAP_LIGHTNING + 1, o->Position, o->Angle, o->Light, 3, 0.05f);
			else if (o->SubType == 12 || o->SubType == 13)
			{
				CreateSprite(BITMAP_LIGHT, o->Position, 1.f, o->Light, NULL);
				CreateSprite(BITMAP_SHINY + 1, o->Position, 1.f, o->Light, NULL, (float)(rand() % 360));
			}
			else if (o->SubType == 44)
			{
				CreateSprite(BITMAP_LIGHT, o->Position, 0.2f, o->Light, NULL);
				CreateSprite(BITMAP_SHINY + 1, o->Position, 0.1f, o->Light, NULL, (float)(rand() % 360));
			}
			else if (o->SubType == 16)
			{
				Vector(0.4f, 0.8f, 1.0f, Light);
				CreateParticleSync(BITMAP_SMOKE, o->Position, o->Angle, Light, 31, 0.8f);
			}
			else if (o->SubType == 46)
			{
				Vector(0.4f, 1.0f, 0.4f, Light);
				CreateParticleSync(BITMAP_SMOKE, o->Position, o->Angle, Light, 31, 0.8f);
			}
			else if (o->SubType == 45)
			{
				Vector(1.f, 1.f, 1.f, Light);
				CreateSprite(BITMAP_FLARE_RED, o->Position, 0.3f, Light, o->Target);
			}
			else
			{
				CreateParticleFpsChecked(BITMAP_LIGHTNING + 1, o->Position, o->Angle, o->Light);
			}
		}
		break;
		case 42:
		{
			if (o->LifeTime >= 60)
			{
				o->Position[2] += timefac(1.f);
				o->Light[0] += timefac(0.002f);
				o->Light[1] += timefac(0.0015f);
				o->Light[2] += timefac(0.011f);
			}
			else
			{
				Vector(0.4f, 0.3f, 2.2f, o->Light);
				o->Velocity += timefac(5.f);
				if (o->Velocity >= 30.f) o->Velocity = 30.f;
			}
			float fOldAngle = o->Angle[2];
			VectorCopy(o->Target->Position, o->TargetPosition);
			o->TargetPosition[2] += (260.f);
			Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, o->Velocity);
			if (Distance <= 35.f)
			{
				o->Live = false;
				PlayBuffer(SOUND_GET_ENERGY);
			}
			else if (Distance <= 70.0f && fabs(fOldAngle - o->Angle[2]) > 20.0f)
			{
				if (o->Velocity >= 20.f) o->Velocity -= timefac(10.f);
			}
			Luminosity = (float)(rand() % 4 + 8) * 0.03f;
			Vector(Luminosity * 0.4f, Luminosity, Luminosity * 0.8f, Light);
			AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);
			CreateParticleFpsChecked(BITMAP_LIGHTNING + 1, o->Position, o->Angle, o->Light, 5, 0.12f);
		}
		break;
		case 43:
		{
			o->Velocity += timefac(5.f);
			if (o->Velocity >= 40.f) o->Velocity = 40.f;
			VectorCopy(o->Target->Position, o->TargetPosition);
			o->TargetPosition[2] += (100.f);
			float TargetAngle = CreateAngle(o->Position[0], o->Position[1], o->TargetPosition[0], o->TargetPosition[1]);
			o->Angle[2] = TargetAngle;
			Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, o->Velocity);
			if (Distance <= 60.f)
			{
				o->Live = false;
				vec3_t vPos;
				VectorCopy(o->Position, vPos);
				vPos[2] -= (60.f);
				CreateBomb(vPos, true, 4);
			}
			else if (Distance >= 550.0f)
			{
				o->Live = false;
			}
			Luminosity = (float)(rand() % 4 + 8) * 0.03f;
			Vector(Luminosity * 1.0f, Luminosity * 0.4, Luminosity * 0.3f, Light);
			AddTerrainLight(o->Position[0], o->Position[1], Light, 1, PrimaryTerrainLight);

			float fLumi;
			vec3_t vPos, vLight;
			VectorCopy(o->Position, vPos);
			fLumi = (sinf(WorldTime * 0.002f) + 1.f) * 0.1f;
			Vector(2.0f + fLumi, 1.0f + fLumi, 1.0f + fLumi, vLight);
			CreateSprite(BITMAP_POUNDING_BALL, vPos, 0.7f + fLumi, vLight, NULL, (WorldTime / 10.0f));
			fLumi = (sinf(WorldTime * 0.002f) + 1.f) * 1.0f;
			Vector(2.0f + (rand() % 10) * 0.03f, 0.4f + (rand() % 10) * 0.03f, 0.4f + (rand() % 10) * 0.03f, vLight);
			CreateSprite(BITMAP_LIGHT, vPos, 2.0f, vLight, NULL, -(WorldTime * 0.1f));
			CreateSprite(BITMAP_LIGHT, vPos, 2.0f, vLight, NULL, (WorldTime * 0.12f));
			Vector(1.0f, 0.6f, 0.4f, vLight);
			CreateParticleSync(BITMAP_SMOKE, vPos, o->Angle, vLight, 31, 1.0f);
		}
		break;
		}
		break;
	case BITMAP_JOINT_HEALING:
		if (o->SubType == 4)
		{
			VectorCopy(o->Target->Position, o->Position);
			VectorAdd(o->TargetPosition, o->Position, o->Position);
			o->Position[2] += timefac(o->Velocity);
			o->Velocity += (timefac(10.f));
			Luminosity = (12 - o->LifeTime._runvalue) * (0.1f);
			Vector(Luminosity * 0.4f, Luminosity * 0.6f, Luminosity * 1.f, o->Light);
		}
		else if (o->SubType == 5)
		{
			Luminosity = ((12 - o->LifeTime._runvalue) * 0.1f);
			Vector(Luminosity * 0.4f, Luminosity * 0.6f, Luminosity * 1.f, o->Light);
		}
		else if (o->SubType == 9)
		{
			VectorSubtract(o->TargetPosition, o->Target->Position, Position);
			VectorCopy(o->Target->Position, o->TargetPosition);
			for (int j = o->NumTails - 1; j >= 0; j--)
			{
				for (int k = 0; k < 4; k++)
					VectorSubtract(o->Tails[j][k], Position, o->Tails[j][k]);
			}
			o->Position[0] = o->TargetPosition[0] + sinf(o->MultiUse * 0.1f) * o->Direction[0];
			o->Position[1] = o->TargetPosition[1] + cosf(o->MultiUse * 0.1f) * o->Direction[0];
			o->Position[2] = o->TargetPosition[2] + 10 + (90 - o->LifeTime._runvalue);
			o->MultiUse += timefac(2.f);
			o->Direction[0] -= timefac(1.f);
			if (o->Direction[0] < 0)
			{
				o->Direction[0] = 0.f;
				o->LifeTime = 0;
				o->life_time_work = 0;
			}
			if (o->LifeTime < 50)
			{
				{
					const double timepowFactor = timepow(1.1f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
			else if (o->LifeTime > 80)
				VectorScale(o->Light, timepow(1.25f), o->Light);
		}
		else if (o->SubType == 10)
		{
			VectorSubtract(o->TargetPosition, o->Target->Position, Position);
			VectorCopy(o->Target->Position, o->TargetPosition);
			for (int j = o->NumTails - 1; j >= 0; j--)
			{
				for (int k = 0; k < 4; k++)
					VectorSubtract(o->Tails[j][k], Position, o->Tails[j][k]);
			}
			o->Position[0] = o->TargetPosition[0] + sinf(o->MultiUse * 0.1f) * o->Direction[0];
			o->Position[1] = o->TargetPosition[1] + cosf(o->MultiUse * 0.1f) * o->Direction[0];
			o->Position[2] = o->TargetPosition[2] + (300 * (o->LifeTime._runvalue / 80.f));
			if (o->Collision) o->MultiUse += timefac(2);
			else o->MultiUse -= timefac(2);
			o->Direction[0] -= timefac(1.f);
			if (o->Direction[0] < 0)
			{
				o->Direction[0] = 0.f;
				o->LifeTime = 0;
				o->life_time_work = 0;
			}
			if (o->LifeTime < 40)
			{
				{
					const double timepowFactor = timepow(1.1);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
			else if (o->LifeTime > 68)
			{
				{
					const double timepowFactor = timepow(1.2);
					o->Light[0] *= timepowFactor;
					o->Light[1] *= timepowFactor;
					o->Light[2] *= timepowFactor;
				}
			}
		}
		else if (o->SubType == 14)
		{
			if (o->LifeTime < 5)
			{
				float fLumi = o->LifeTime._runvalue / 5.f;
				VectorScale(o->Light, fLumi, o->Light);
			}
			o->Scale *= timepow(1.05f);
			VectorCopy(o->Target->Position, o->Position);
		}
		else if (o->SubType == 15)
		{
			o->Velocity += timefac(4.f);
			VectorCopy(o->Target->Position, p);
			MoveHumming(o->Position, o->Angle, p, 10.f);
			{
				const double timepowFactor = timepow(1.08f);
				o->Light[0] /= timepowFactor;
				o->Light[1] /= timepowFactor;
				o->Light[2] /= timepowFactor;
			}
			CreateSprite(BITMAP_SHINY + 1, p, (float)(rand() % 4 + 4) * 0.2f, o->Light, o->Target, (float)(rand() % 360));
		}
		else if (o->SubType == 16)
		{
			o->Velocity += (timefac(4.f));
			VectorCopy(o->Target->Position, p);
			MoveHumming(o->Position, o->Angle, p, 10.f);
			{
				const double timepowFactor = timepow(1.08f);
				o->Light[0] /= timepowFactor;
				o->Light[1] /= timepowFactor;
				o->Light[2] /= timepowFactor;
			}
			CreateSprite(BITMAP_SHINY + 1, p, (float)(rand() % 4 + 4) * 0.2f, o->Light, o->Target, (float)(rand() % 360), 1);
		}
		else
		{
			if (o->SubType == 6 || o->SubType == 7) o->Velocity += timefac(2.f);
			else o->Velocity += timefac(4.f);

			if (o->SubType == 6 || o->SubType == 7 || o->SubType == 12)
				VectorCopy(o->TargetPosition, p);
			else
			{
				if (o->SubType == 8 || o->SubType == 13 || o->SubType == 17)
				{
					VectorCopy(o->TargetPosition, p);
					if (o->LifeTime > 10) MoveHumming(o->Position, o->Angle, p, 10.f);
					else if (o->LifeTime < 6)
					{
						{
							const double timepowFactor = (timepow(1.8f));
							o->Light[0] /= timepowFactor;
							o->Light[1] /= timepowFactor;
							o->Light[2] /= timepowFactor;
						}
					}
					if (o->SubType == 13) CreateSprite(BITMAP_LIGHT, o->Position, 1.f, o->Light, NULL);
					else CreateSprite(BITMAP_LIGHT, o->Position, 1.f, o->Light, NULL);
				}
				else
				{
					VectorCopy(o->Target->Position, p);
					p[2] += 120.f;
					MoveHumming(o->Position, o->Angle, p, 10.f);
				}
			}
			Luminosity = ((12 - (double)o->LifeTime) * 0.1f);
			switch (o->SubType)
			{
			case 1: Vector(Luminosity * 0.4f, Luminosity * 0.6f, Luminosity * 1.f, o->Light); break;
			case 2: Vector(Luminosity * 0.4f, Luminosity * 1.f, Luminosity * 0.6f, o->Light); break;
			case 3: Vector(Luminosity * 1.f, Luminosity * 0.6f, Luminosity * 0.4f, o->Light); break;
			case 11: Vector(Luminosity * 0.9f, Luminosity * 0.49f, Luminosity * 0.04f, o->Light); break;
			case 12: Vector(Luminosity * 0.9f, Luminosity * 0.39f, Luminosity * 0.03f, o->Light); break;
			}
			if (o->SubType == 6)
			{
				if (o->LifeTime <= 10)
				{
					vec3_t Light;
					float fAlpha = ((float)(6 - abs((double)o->LifeTime - 6)) * 0.15f);
					Light[0] = Light[1] = Light[2] = fAlpha;
					CreateSprite(BITMAP_SHINY + 1, p, ((float)(rand() % 8 + 8) * 0.05f), Light, o->Target, (float)(rand() % 360));
				}
			}
			else if (o->SubType != 7 && o->SubType != 8 && o->SubType != 12)
			{
				if (o->life_time_work == standlimit(1))
					CreateSprite(BITMAP_SHINY + 1, p, ((float)(rand() % 8 + 8) * 0.2f), o->Light, o->Target, (float)(rand() % 360));
				if (o->SubType == 11)
				{
					Luminosity = (float)(rand() % 4 + 4) * (0.01f);
					Vector(Luminosity, Luminosity, Luminosity, Light);
					AddTerrainLight(p[0], p[1], Light, 1, PrimaryTerrainLight);
				}
			}
		}
		break;
	case BITMAP_2LINE_GHOST:
	{
		if (o->SubType == 0)
		{
			if ((o->life_time_work % standlimit(16)) <= standlimit(7))
			{
				o->m_sTargetIndex = 10;
				o->Angle[2] += timefac(o->m_sTargetIndex);
			}
			else
			{
				o->m_sTargetIndex = -10;
				o->Angle[2] += timefac(o->m_sTargetIndex);
			}
			CreateParticleSync(BITMAP_SMOKE, o->Position, o->Angle, o->Light, 69, 1.0f);
		}
		else if (o->SubType == 1)
		{
			float TargetAngleH = CreateAngle(o->Position[0], o->Position[1], o->TargetPosition[0], o->TargetPosition[1]);
			o->Angle[2] = TargetAngleH - 65;

			float TargetAngleV;
			vec3_t Range;
			VectorSubtract(o->Position, o->TargetPosition, Range);
			float Distance = sqrtf(Range[0] * Range[0] + Range[1] * Range[1]);
			if (Distance > 60)
			{
				TargetAngleV = 360.f - CreateAngle(o->Position[2], Distance, o->TargetPosition[2], 0.f);
				o->Angle[0] = TurnAngle2(o->Angle[0], TargetAngleV, 3.0f);
			}
			else
			{
				o->Angle[2] = TargetAngleH - 90;
			}
		}
	}
	break;
	case BITMAP_JOINT_SPIRIT:
	case BITMAP_JOINT_SPIRIT2:
		if (o->SubType == 0 || o->SubType == 5 || o->SubType == 19 || o->SubType == 26 || o->SubType == MOBILE_EVIL_SPIRIT_SUBTYPE)
		{
			const bool mobileSpirit = (o->SubType == MOBILE_EVIL_SPIRIT_SUBTYPE);
			const bool evilSpiritEnhanced = (o->SubType == 26);
			const bool attackSpirit = evilSpiritEnhanced ? (o->Scale >= 80.f) : (o->Scale == 80.f);

			if (attackSpirit)
			{
				if (o->SubType == 5)
					CreateEffectSync(MODEL_LASER, o->Position, o->Angle, o->Light, 3);
				else if (mobileSpirit)
					CreateEffect(MODEL_LASER, o->Position, o->Angle, o->Light, MOBILE_EVIL_HEAD_SUBTYPE);
				else
					CreateEffectSync(MODEL_LASER, o->Position, o->Angle, o->Light, 0);

				if (battleCastle::IsBattleCastleStart())
				{
					DWORD att = TERRAIN_ATTRIBUTE(o->Position[0], o->Position[1]);
					if ((att & TW_NOATTACKZONE) == TW_NOATTACKZONE)
					{
						o->Velocity = 0.f;
						o->LifeTime /= timepow(5.f);
						o->life_time_work /= 5;
						break;
					}
				}

				if (o->life_time_work % standlimit(15) == 0 && o->Target == &Hero->Object)
					AttackCharacterRange(o->Skill, o->Position, evilSpiritEnhanced ? 550.f : 150.f, o->Weapon, o->PKKey, o->m_bySkillSerialNum);
			}
			else if (o->SubType == 19)
				CreateEffectSync(MODEL_SKULL, o->Position, o->Angle, o->Light);

			if (o->Target == NULL)
				break;

			VectorCopy(o->Target->Position, o->TargetPosition);
			o->TargetPosition[2] += evilSpiritEnhanced ? 105.f : 80.f;

			Distance = sqrtf(dx * dx + dy * dy);

			if (o->SubType == 5)
				MoveHumming(o->Position, o->Angle, o->TargetPosition, 2.f);
			else if (evilSpiritEnhanced)
				MoveHumming(o->Position, o->Angle, o->TargetPosition, 12.f);
			else
				MoveHumming(o->Position, o->Angle, o->TargetPosition, 10.f);

			if (!o->Collision && Distance <= (o->Velocity * 2.f * (mobileSpirit ? (float)timefac(1.f) : 1.f)))
				o->Collision = true;

			if (o->SubType != 5)
			{
				if (mobileSpirit)
				{
					// Match independent mobile axis noise and per-update damping.
					o->Direction[0] += (float)(rand() % 32 - 16) * 0.2f;
					o->Direction[2] += (float)(rand() % 32 - 16) * 0.8f;
					o->Angle[0] += timefac(o->Direction[0]);
					o->Angle[2] += timefac(o->Direction[2]);
					o->Direction[0] *= 0.6f;
					o->Direction[2] *= 0.8f;
				}
				else
				{
				const float randomScale = evilSpiritEnhanced ? 0.72f : 1.0f;
				float randuin = (float)(rand() % 32 - 16);
				o->Direction[0] += randuin * (0.2f * randomScale) * timefac(1.0);
				o->Direction[2] += randuin * (0.8f * randomScale) * timefac(1.0);
				o->Angle[0] += timefac(o->Direction[0]);
				o->Angle[2] += timefac(o->Direction[2]);
				o->Direction[0] *= timepow(0.6f);
				o->Direction[2] *= timepow(0.8f);
				}
			}

			Height = RequestTerrainHeight(o->Position[0], o->Position[1]);
			if (o->Position[2] < Height + 100.f)
			{
				o->Direction[0] = 0.f;
				o->Angle[0] = -5.f;
			}
			if (o->Position[2] > Height + 400.f)
			{
				o->Direction[0] = 0.f;
				o->Angle[0] = 5.f;
			}

			if (evilSpiritEnhanced)
			{
				// Keep Evil Spirit BLACK.  A slow + fast grayscale pulse changes
				// density/visibility without introducing purple/blue coloration.
				const float slowPulse = 0.79f + 0.12f * sinf(WorldTime * 0.008f + o->Angle[2] * 0.025f);
				const float fastPulse = 0.97f + 0.03f * sinf(WorldTime * 0.018f + o->Angle[0] * 0.035f);
				const float pulse = slowPulse * fastPulse;
				if (o->Scale >= 80.f)
				{
					const float darkness = 0.88f * pulse;
					Vector(darkness, darkness, darkness, o->Light);

					// Only the local player's attack darkens a very small area around the
					// moving spirit.  This gives black energy more presence without adding
					// colored glow or expensive extra sprites in crowded scenes.
					if (o->Target == &Hero->Object)
					{
						Vector(-0.055f * pulse, -0.055f * pulse, -0.055f * pulse, Light);
						AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);
					}
				}
				else
				{
					const float coreDarkness = 0.42f * pulse;
					Vector(coreDarkness, coreDarkness, coreDarkness, o->Light);
				}
			}
			else if (mobileSpirit)
			{
				const float age = 49.f - o->LifeTime._runvalue;
				const float release = WizardVisual::Ramp(o->LifeTime._runvalue / 16.f);
				const float rise = WizardVisual::Ramp(age / 6.f);
				const float fade = rise * release;
				const float shadow = (attackSpirit ? .78f : .48f) * fade;
				Vector(shadow, shadow, shadow, o->Light);
			}
			else if (o->SubType != 19)
			{
				Luminosity = (double)o->LifeTime * 0.1f;
				Vector(Luminosity, Luminosity, Luminosity, o->Light);
				Luminosity = -(float)(rand() % 4 + 4) * 0.01f;
				Vector(Luminosity, Luminosity, Luminosity, Light);
				AddTerrainLight(o->Position[0], o->Position[1], Light, 4, PrimaryTerrainLight);
			}
		}
		else if (o->SubType == 1)
		{
			Vector(.8f, 0.4f, 1.f, Light);
			CreateSprite(BITMAP_LIGHT, o->Position, 4.0f, Light, o->Target, (float)(rand() % 360), 0);
		}
		else if (o->SubType == 3 || o->SubType == 13)
		{
			float Scale = 3.f;
			if (o->SubType != 13 || o->LifeTime > 28)
			{
				vec3_t vRot;
				GetMagicScrew(iIndex, vRot);
				VectorScale(vRot, 50.f, vRot);
				interpolatesum(o->Position, vRot);
				Vector(1.0f, 0.5f, 0.1f, Light);
			}
			else if (o->Target != NULL)
			{
				if (rand() % 2 == 0)
				{
					if (o->Angle[0] < -90) o->Angle[0] += (timefac(20.f));
					else o->Angle[0] -= (timefac(20.f));
				}
				float Distance;
				if (o->SubType == 13)
				{
					VectorCopy(o->Target->Position, Position);
					Position[0] += (timefac(rand() % 150 - 70.f));
					Position[1] += (timefac(rand() % 150 - 70.f));
					Position[2] += (timefac(50.f));
					Distance = MoveHumming(o->Position, o->Angle, Position, (o->Velocity - 20));
				}
				else
					Distance = MoveHumming(o->Position, o->Angle, o->Target->Position, (o->Velocity - 20));

				if (o->Velocity > 50.f) o->Velocity = 50.f;
				else o->Velocity += timefac(1.f);

				if (Distance < 50.f) o->LifeTime -= timefac(1.f);
				if (o->LifeTime < 10)
				{
					{
						const double timepowFactor = (timepow(1.2f));
						o->Light[0] /= timepowFactor;
						o->Light[1] /= timepowFactor;
						o->Light[2] /= timepowFactor;
					}
					VectorCopy(o->Light, Light);
				}
				if (o->SubType == 13)
				{
					VectorCopy(o->Light, Light);
					Scale = 2.f * (o->LifeTime._runvalue / 10) + 2.f;
				}
			}
			CreateSprite(BITMAP_LIGHT, o->Position, Scale, Light, o->Target, (float)(rand() % 360), 0);
			CreateSprite(BITMAP_SHINY + 1, o->Position, Scale / 2.f, Light, o->Target, (float)(rand() % 360), 0);
		}
		else if (o->SubType == 2 || o->SubType == 6 || o->SubType == 7 || o->SubType == 21 || o->SubType == 22 || o->SubType == 23)
		{
			vec3_t Angle;
			switch (o->SubType)
			{
			case 2: Vector(1.f, 0.5f, 0.1f, Light); break;
			case 21: Vector(0.1f, 0.5f, 1.f, Light); break;
			case 22:
			case 23:
				Vector(1.0f, 1.0f, 1.0f, Light);
				break;
			case 7:
			case 6:
				switch (o->Skill)
				{
				case 0: Vector(0.3f, 0.3f, 1.f, Light); break;
				case 1: Vector(0.5f, 0.5f, 0.5f, Light); break;
				}
				break;
			}
			if (o->LifeTime < 10)
			{
				{
					const double timepowFactor = (timepow(1.2f));
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
				VectorCopy(o->Light, Light);
			}
			else if (o->LifeTime > 18 && o->LifeTime < 20 && (o->SubType == 2 || o->SubType == 21))
			{
				Vector(0.f, 0.f, (float)(rand() % 360), Angle);
				Position[0] = o->StartPosition[0] + rand() % 200 - 100;
				Position[1] = o->StartPosition[1] + rand() % 200 - 100;
				Position[2] = o->StartPosition[2] - 200;
				if (o->SubType == 2)
					CreateJointSync(BITMAP_FLARE, Position, Position, Angle, 2, NULL, 40);
			}
			if (o->SubType == 22 || o->SubType == 23)
				CreateSprite(BITMAP_FLAME, o->Position, (o->Scale + (20 - o->LifeTime._runvalue) / 5), Light, o->Target, (float)(rand() % 360), 0);
			else
				CreateSprite(BITMAP_LIGHT, o->Position, (4.0f + (20 - o->LifeTime._runvalue) / 5), Light, o->Target, (float)(rand() % 360), 0);
			o->Velocity += timefac(5.f);
		}
		else if (8 == o->SubType)
		{
			if (o->LifeTime < 42)
			{
				o->Velocity = 50.f;
				if (o->Angle[0] <= 180.0f) o->Angle[0] = 180.0f;
				if (o->Angle[0] <= 360.0f) o->Angle[0] += timefac(rand() % 3 + 2.0f);
			}
			else
			{
				o->Velocity = 10.f;
				o->Angle[0] = 110.0f;
			}
		}
		else if (10 == o->SubType)
		{
			o->Velocity = 50.f;
			o->Angle[2] -= timefac(50.0f);
		}
		else if (o->SubType == 9)
		{
			o->Position[0] += timefac(rand() % 10 - 5.f);
			o->Position[1] += timefac(rand() % 10 - 5.f);
			o->Position[2] += timefac(o->Velocity);
			o->Velocity += timefac(1.f);
			if (o->LifeTime < 10)
			{
				{
					const double timepowFactor = timepow(1.15f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
		}
		else if (o->SubType == 11)
		{
			Vector(1, 1, 1, Light);
			vec3_t Position;
			VectorCopy(o->Position, Position);
			o->Angle[0] = (float)o->LifeTime;
			CreateParticleSync(BITMAP_FIRE + 1, Position, o->Angle, Light, 5, 0.9f);
			if (rand() % 200 == 0)
				CreateJointSync(BITMAP_JOINT_SPIRIT, Position, Position, o->Angle, 12, NULL, 0.9f);
			o->Position[0] += timefac(cosf(o->Angle[2]) * 20.0f);
			o->Position[1] += timefac(sinf(o->Angle[2]) * 20.0f);
		}
		else if (o->SubType == 12)
		{
			Vector(1, 1, 1, Light);
			vec3_t Position;
			VectorCopy(o->Position, Position);
			Vector(1.0f, 0.2f, 0.1f, Light);
			CreateParticleSync(BITMAP_SMOKE + 3, Position, o->Angle, Light, 0, (float)(rand() % 32 + 48) * 0.01f);
			Vector(1, 1, 1, Light);
			CreateParticleSync(BITMAP_FIRE + 1, Position, o->Angle, Light, 6, 0.6f);
		}
		else if (o->SubType == 14)
		{
			o->Angle[0] -= timefac(2.0f);
			const int variation = rand() % 5;
			if (variation == 0)
				CreateParticleSync(BITMAP_WATERFALL_3, o->Position, o->Angle, o->Light, 2);
			else if (variation <= 2)
				CreateParticleSync(BITMAP_WATERFALL_4, o->Position, o->Angle, o->Light, 2);
			else
				CreateParticleSync(BITMAP_WATERFALL_5, o->Position, o->Angle, o->Light, 4);
		}
		else if (o->SubType == 29)
		{
			Vector(1, 1, 1, Light);
			vec3_t Position;
			VectorCopy(o->Position, Position);
			o->Angle[0] -= timefac(2.0f);
			const float heading = o->Angle[2] * Q_PI / 180.f;
			o->Position[0] += timefac(sinf(heading) * 18.f);
			o->Position[1] -= timefac(cosf(heading) * 18.f);
			CreateParticleSync(BITMAP_FIRE, o->Position, o->Angle, Light, 7, 0.7f);
		}
		else if (o->SubType == 15)
		{
			Vector(1, 1, 1, Light);
			vec3_t Position;
			VectorCopy(o->Position, Position);
			o->PKKey += (30);
			if (o->LifeTime < 35)
			{
				CreateParticleSync(BITMAP_FIRE, Position, o->Angle, Light, 7, 1.0f);
				if (rand() % 2 == 0)
				{
					Position[0] -= (timefac(sinf(o->Angle[2]) * (40.0f - o->PKKey * 0.1f)));
					Position[1] += (timefac(cosf(o->Angle[2]) * (40.0f - o->PKKey * 0.1f)));
					Position[2] = 350;
					vec3_t Angle;
					for (int i = 0; i < 2; ++i)
					{
						Vector(0.f, 0.f, i * 3.f, Angle);
						CreateJointSync(BITMAP_JOINT_SPIRIT, Position, Position, Angle, 14, NULL, 0.9f);
					}
				}
				if (o->Target != NULL)
				{
					if (o->Target->Angle[0] != 0) o->Target->Angle[0] = 0;
					if (o->Target->LifeTime._runvalue > 5) o->Target->Alpha = 1.0f;
					VectorCopy(o->Position, Position);
					Position[0] += timefac(sinf(o->Angle[2]) * (30.0f + o->PKKey * 0.1f));
					Position[1] -= timefac(cosf(o->Angle[2]) * (30.0f + o->PKKey * 0.1f));
					VectorCopy(Position, o->Target->Position);
					if (o->Target->Angle[0] != 0) o->Target->Angle[0] = 0;
					o->Target->Angle[1] = 0;
				}
			}
			o->Position[0] += timefac(sinf(o->Angle[2]) * (30.0f + o->PKKey * 0.1f));
			o->Position[1] -= timefac(cosf(o->Angle[2]) * (30.0f + o->PKKey * 0.1f));
		}
		else if (o->SubType == 16)
		{
			Vector(1, 1, 1, Light);
			vec3_t Position;
			VectorCopy(o->Position, Position);
			o->Angle[0] = (float)o->LifeTime;
			CreateParticleSync(BITMAP_WATERFALL_5, o->Position, o->Angle, o->Light, 4);
			o->Position[0] += timefac(cosf(o->Angle[2]) * 30.0f);
			o->Position[1] += timefac(sinf(o->Angle[2]) * 30.0f);
		}
		else if (o->SubType == 17)
		{
			Vector(1, 1, 1, Light);
			vec3_t Position, Angle;
			VectorCopy(o->Position, Position);
			if (o->life_time_work == standlimit(100))
			{
				for (int i = 0; i < 120; ++i)
				{
					Vector(0.f, 0.f, i * 3.f, Angle);
					CreateJointFpsChecked(BITMAP_JOINT_SPIRIT, Position, o->Position, Angle, 16, NULL, 0.9f);
				}
			}
		}
		else if (o->SubType == 18)
		{
			o->Velocity += timefac(3.0f);
			o->Angle[0] = -90.0f;
			size_t add = (size_t)(o->life_time_work % standlimit(12));
			if (add <= standlimit(5)) o->PKKey += timefac(6);
			else o->PKKey -= timefac(6);
			o->Angle[0] -= timefac(o->PKKey);
			o->Angle[2] += timefac(10);
			if (o->Target != NULL)
			{
				if (o->Target->LifeTime._runvalue > 5) o->Target->Alpha = 1.0f;
				VectorCopy(o->Position, o->Target->Position);
			}
			VectorCopy(o->Position, Position);
			Vector(1, 1, 1, Light);
			CreateParticleSync(BITMAP_SMOKE, Position, o->Angle, Light, 19, 7.f);
		}
		else if (o->SubType == 20)
		{
			if (o->LifeTime < 42)
			{
				o->Velocity = 50.f;
				if (o->Angle[0] <= 180.0f) o->Angle[0] = 180.0f;
				if (o->Angle[0] <= 360.0f) o->Angle[0] += timefac(rand() % 3 + 2.0f);
			}
			else
			{
				o->Velocity = 10.f;
				o->Angle[0] = 110.0f;
			}
		}
		else if (o->SubType == 24)
		{
			if (o->Target == NULL || o->Target->Live == false)
			{
				o->Live = false;
				break;
			}
			vec3_t vPos;
			VectorCopy(o->TargetPosition, vPos);
			vPos[2] += (80.f);
			MoveHumming(o->Position, o->Angle, vPos, 5.f);
			o->Direction[0] += timefac((float)(rand() % 32 - 16) * (0.2f));
			o->Direction[2] += timefac((float)(rand() % 32 - 16) * (0.8f));
			o->Angle[0] += timefac(o->Direction[0]);
			o->Angle[2] += timefac(o->Direction[2]);
			o->Direction[0] *= timepow(0.6f);
			o->Direction[2] *= timepow(0.8f);
			if (o->LifeTime < 30) Luminosity = o->LifeTime._runvalue / 30.f;
			else if (o->LifeTime > 144) Luminosity = (160 - o->LifeTime._runvalue) / 15.f;
			else Luminosity = 1.0f;
			Vector(0.7f * Luminosity, 0.7f * Luminosity, 0.9f * Luminosity, o->Light);
			if (o->Target != NULL)
			{
				VectorCopy(o->Position, o->Target->Position);
				VectorCopy(o->Angle, o->Target->Angle);
			}
		}
		else if (o->SubType == 25)
		{
			if (o->LifeTime < 10)
			{
				{
					const double timepowFactor = (timepow(1.45f));
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
				if (o->Light[0] < 0.2f) o->Live = false;
			}
			else
			{
				o->Position[0] += timefac(rand() % 16 - 8.f);
				o->Position[1] += timefac(rand() % 16 - 8.f);
				o->Position[2] += timefac(o->Velocity);
				o->Scale += (timefac(3.0f));
			}
			CreateSprite(BITMAP_LIGHT, o->Position, 0.5f, o->Light, o->Target);
			CreateSprite(BITMAP_DS_SHOCK, o->Position, 0.15f, o->Light, o->Target);
			if (o->life_time_work == standlimit(10))
				CreateEffectFpsChecked(BITMAP_FIRECRACKER0002, o->Position, o->Angle, o->Light, o->Skill);
		}
		break;
	case BITMAP_JOINT_SPARK:
		if (o->SubType == 1)
		{
			o->Velocity += timefac(0.3f);
			o->Light[0] /= timepow(1.4f);
			o->Light[1] = o->Light[0];
			o->Light[2] = o->Light[0];
		}
		else if (o->SubType == 3 || o->SubType == 4)
		{
			o->Velocity += (timefac(0.1f));
			o->Light[0] /= (timepow(1.1f));
			o->Light[1] = o->Light[0];
			o->Light[2] = o->Light[0];
		}
		break;
	case BITMAP_JOINT_FIRE:
		Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 0.f);
		AngleMatrix(o->Angle, Matrix);
		CreateTail(o, Matrix);
		if (Distance <= o->Velocity)
		{
			o->Live = false;
			CreateParticle(BITMAP_EXPLOTION, o->Position, o->Angle, o->Light);
			break;
		}
		Luminosity = (float)(rand() % 4 + 4) * 0.1f;
		Vector(Luminosity, Luminosity * 0.6f, Luminosity * 0.2f, Light);
		AddTerrainLight(o->Position[0], o->Position[1], Light, 4, PrimaryTerrainLight);
		Vector(0.f, -o->Velocity, 0.f, Position);
		VectorRotate(Position, Matrix, p);
		interpolatesum(o->Position, p);
		break;
	case MODEL_SPEARSKILL:
		if (o->SubType == 18)
		{
			UpdateDeathStabJoint(o);
			break;
		}
		if (o->m_iChaIndex != -1)
		{
			CHARACTER* pCharacter = gmCharacters->GetCharacter(o->m_iChaIndex);
			if (pCharacter)
			{
				if (o->SubType == 4)
				{
					if (pCharacter->Helper.Type == MODEL_HELPER + 37 && !pCharacter->SafeZone)
						o->SubType = 9;
				}
				else if (o->SubType == 9)
				{
					if (pCharacter->Helper.Type != MODEL_HELPER + 37 || pCharacter->SafeZone)
						o->SubType = 4;
				}
				else if (o->SubType == 10)
				{
					if ((pCharacter->Helper.Type == MODEL_HELPER + 2
						|| pCharacter->Helper.Type == MODEL_HELPER + 3
						|| pCharacter->Helper.Type == MODEL_HELPER + 4
						|| pCharacter->Helper.Type == MODEL_HELPER + 37) && pCharacter->SafeZone == false)
						o->SubType = 11;
				}
				else if (o->SubType == 11)
				{
					if ((pCharacter->Helper.Type != MODEL_HELPER + 2
						&& pCharacter->Helper.Type != MODEL_HELPER + 3
						&& pCharacter->Helper.Type != MODEL_HELPER + 4
						&& pCharacter->Helper.Type != MODEL_HELPER + 37) || pCharacter->SafeZone == true)
						o->SubType = 10;
				}
			}
		}
		if (o->SubType == 2)
		{
			if (!o->Target || !o->Target->Live)
			{
				o->Target = NULL;
				break;
			}
			o->Scale = (float)o->LifeTime * 3.0f;
			float fRate1 = max(0.0f, min(((float)o->LifeTime - 10) / (float)10, 1.0f));
			float fRate2 = 1.0f - fRate1;
			vec3_t MagicPos, TargetPos;
			GetMagicScrew(iIndex * 17721, MagicPos, (1.4f));
			VectorScale(MagicPos, (300.0f), MagicPos);
			VectorAdd(MagicPos, o->TargetPosition, MagicPos);
			VectorCopy(o->Target->m_vPosSword, TargetPos);
			for (int i = 0; i < 3; ++i)
				o->Position[i] = fRate2 * TargetPos[i] + fRate1 * MagicPos[i];
		}
		else if (o->SubType == 3)
		{
			if (!o->Target->Live)
			{
				o->LifeTime = 0;
				o->Live = false;
				o->life_time_work = standlimit((int)o->LifeTime);
				break;
			}
			if ((rand() % 5) == 0) o->LifeTime -= (timefac(5));
			else if ((rand() % 2) == 0) o->LifeTime += timefac(1.f);
			o->Direction[0] = (sinf(((double)o->LifeTime - o->Direction[1]) * 0.05f) * 3.f);
			o->Position[0] += timefac(o->Direction[0]);

			if (o->Target != NULL)
			{
				float fAlpha;
				if (o->Target->LifeTime._runvalue > 50) fAlpha = (100 - o->Target->LifeTime._runvalue) / 40.f;
				else fAlpha = o->Target->LifeTime._runvalue / 10.f;
				if (fAlpha > 1.f) fAlpha = 1.f;
				o->Light[0] = o->Target->Light[0] * fAlpha;
				o->Light[1] = o->Target->Light[1] * fAlpha;
				o->Light[2] = o->Target->Light[2] * fAlpha;
			}
		}
		else if (o->SubType == 5 || o->SubType == 6 || o->SubType == 7)
		{
			for (int i = 0; i < 3; ++i)
			{
				o->Angle[2] += timefac(10.f);
				AngleMatrix(o->Angle, Matrix);
				VectorRotate(o->Direction, Matrix, Position);
				VectorAdd(o->StartPosition, Position, o->Position);
				CreateTail(o, Matrix);

				if (o->Weapon == 0)
				{
					o->Direction[1] *= timepow(0.95f);
					if (o->Direction[1] < 10.f) o->Direction[1] = -10.f;
				}
				if (o->Weapon > 40)
				{
					o->Direction[1] -= timefac(20.f);
					o->Angle[2] -= timefac(5.f);
					o->Scale += timefac(15.f);
				}
				if (o->Direction[1] < 0)
				{
					if (o->Weapon == 40 && o->SubType <= 6)
						CreateEffectFpsChecked(BITMAP_SHOCK_WAVE, o->StartPosition, o->Angle, o->Light, 3);
					o->Weapon++;
					if (o->Weapon < 20)
					{
						o->Direction[1] = -30.f;
						o->Scale = 40.f;
					}
					else o->StartPosition[2] += (5.f);
				}
			}
			if (o->LifeTime < 10)
			{
				{
					const double timepowFactor = timepow(1.2f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
			o->Scale -= timefac(5.f);
		}
		else if (o->SubType == 8)
		{
			o->Angle[2] += timefac(25.f);
			AngleMatrix(o->Angle, Matrix);
			VectorRotate(o->Direction, Matrix, Position);
			VectorAdd(o->StartPosition, Position, o->Position);
			CreateTail(o, Matrix);
			o->StartPosition[2] += (15.f);
		}
		else
		{
			if (!o->Target->Live)
			{
				o->LifeTime = 0;
				o->Live = false;
				o->life_time_work = standlimit((int)o->LifeTime);
				break;
			}
			if (o->SubType == 10 || o->SubType == 11)
			{
				float fLumi = (float)(rand() % 4 + 4) * 0.1f;
				Vector(fLumi * 1.5f, fLumi * 0.6f, fLumi * 0.6f, Light);
				AddTerrainLight(o->Position[0], o->Position[1], Light, 1, PrimaryTerrainLight);
				if (rand() % 10 == 0)
				{
					fLumi *= (0.2f);
					Vector(0.9f + fLumi, 0.5f + fLumi, 0.5f + fLumi, Light);
					CreateParticleSync(BITMAP_SPARK + 1, o->Position, o->Angle, Light, 19);
				}
			}
			if (o->SubType == 4 || o->SubType == 9)
			{
				if (g_isCharacterBuff(o->Target, eBuff_Defense) || g_isCharacterBuff(o->Target, eBuff_HelpNpc))
				{
					o->LifeTime = 100;
					o->life_time_work = standlimit((int)o->LifeTime);
				}
				else
				{
					o->LifeTime = 0;
					o->Live = false;
					o->life_time_work = standlimit((int)o->LifeTime);
					break;
				}
			}
			if (o->SubType == 4 || o->SubType == 9
				|| o->SubType == 10 || o->SubType == 11
				|| o->SubType == 14 || o->SubType == 16)
			{
				for (int j = o->NumTails - 1; j >= 0; j--)
				{
					for (int k = 0; k < 4; k++)
						VectorSubtract(o->Tails[j][k], o->TargetPosition, o->Tails[j][k]);
				}
			}
			if (o->SubType == 14)
			{
				vec3_t vRelative;
				BMD* pModel = gmClientModels->GetModel(o->Target->Type);
				Vector(0, 0, 0, vRelative);
				if (pModel)
				{
					pModel->TransformPosition(o->Target->BoneTransform[37], vRelative, o->TargetPosition, false);
					VectorScale(o->TargetPosition, pModel->BodyScale, o->TargetPosition);
					VectorAdd(o->Target->Position, o->TargetPosition, o->TargetPosition);
				}
			}
			else if (o->SubType == 15 || o->SubType == 17)
			{
				if (o->Target->Owner == NULL)
				{
					o->Live = false;
					break;
				}
				for (int j = o->NumTails - 1; j >= 0; j--)
				{
					for (int k = 0; k < 4; k++)
						VectorSubtract(o->Tails[j][k], o->StartPosition, o->Tails[j][k]);
				}
				VectorCopy(o->Target->Owner->Position, o->StartPosition);
				VectorCopy(o->Target->Position, o->TargetPosition);
				for (int j = o->NumTails - 1; j >= 0; j--)
				{
					for (int k = 0; k < 4; k++)
						VectorAdd(o->Tails[j][k], o->StartPosition, o->Tails[j][k]);
				}
			}
			else
			{
				VectorCopy(o->Target->Position, o->TargetPosition);
				o->TargetPosition[2] += (10.f);
			}

			if (o->SubType == 4 || o->SubType == 9
				|| o->SubType == 10 || o->SubType == 11
				|| o->SubType == 14 || o->SubType == 16)
			{
				for (int j = o->NumTails - 1; j >= 0; j--)
				{
					for (int k = 0; k < 4; k++)
						VectorAdd(o->Tails[j][k], o->TargetPosition, o->Tails[j][k]);
				}
			}

			vec3_t vDir, vDirTemp;
			double iFrame = gsteady_clock->GetDeltAccumulated();
			iFrame = ((iIndex % 2) ? iFrame : -iFrame) + iIndex * 53731;
			float fSpeed[3] = { 0.048f, 0.0613f, 0.1113f };
			if (o->SubType == 1)
			{
				fSpeed[0] *= (0.5f);
				fSpeed[1] *= (0.5f);
				fSpeed[2] *= (0.5f);
			}
			float fSinAdd, fCosAdd;
			if (o->SubType == 0)
			{
				// Keep fractional motion when the joint index adds millions to the phase.
				const double pitch = (iFrame + 55555.) * fSpeed[0];
				const double yaw = iFrame * fSpeed[1];
				const double roll = (iFrame + 11111.) * fSpeed[2];
				const double sinPitch = std::sin(pitch);
				vDirTemp[0] = float(sinPitch * std::cos(yaw));
				vDirTemp[1] = float(sinPitch * std::sin(yaw));
				vDirTemp[2] = float(std::cos(pitch));
				fSinAdd = float(std::sin(roll));
				fCosAdd = float(std::cos(roll));
			}
			else
			{
				vDirTemp[0] = sinf((float)(iFrame + 55555) * fSpeed[0]) * cosf((float)iFrame * fSpeed[1]);
				vDirTemp[1] = sinf((float)(iFrame + 55555) * fSpeed[0]) * sinf((float)iFrame * fSpeed[1]);
				vDirTemp[2] = cosf((float)(iFrame + 55555) * fSpeed[0]);

				fSinAdd = sinf((float)(iFrame + 11111) * fSpeed[2]);
				fCosAdd = cosf((float)(iFrame + 11111) * fSpeed[2]);
			}
			vDir[2] = vDirTemp[0];
			vDir[1] = fSinAdd * vDirTemp[1] + fCosAdd * vDirTemp[2];
			vDir[0] = fCosAdd * vDirTemp[1] - fSinAdd * vDirTemp[2];

			switch (o->SubType)
			{
			case 0:
			case 4:
				o->Position[0] = o->TargetPosition[0] + vDir[0] * 80.0f;
				o->Position[1] = o->TargetPosition[1] + vDir[1] * 80.0f;
				o->Position[2] = 110.0f + o->TargetPosition[2] + vDir[2] * 120.0f;
				break;
			case 9:
				o->Position[0] = o->TargetPosition[0] + vDir[0] * 80.0f;
				o->Position[1] = o->TargetPosition[1] + vDir[1] * 80.0f;
				o->Position[2] = 140.0f + o->TargetPosition[2] + vDir[2] * 120.0f;
				break;
			case 10:
				o->Position[0] = o->TargetPosition[0] + vDir[0] * 60.0f;
				o->Position[1] = o->TargetPosition[1] + vDir[1] * 60.0f;
				o->Position[2] = 50.0f + o->TargetPosition[2] + vDir[2] * 60.0f;
				break;
			case 11:
				o->Position[0] = o->TargetPosition[0] + vDir[0] * 60.0f;
				o->Position[1] = o->TargetPosition[1] + vDir[1] * 60.0f;
				o->Position[2] = 100.0f + o->TargetPosition[2] + vDir[2] * 60.0f;
				break;
			case 1:
				o->Position[0] = o->TargetPosition[0] + vDir[0] * 70.0f;
				o->Position[1] = o->TargetPosition[1] + vDir[1] * 70.0f;
				o->Position[2] = o->TargetPosition[2] + vDir[2] * 140.0f;
				Vector(0.2f, 0.2f, 0.4f + 0.2f * fSinAdd, o->Light);
				break;
			case 14:
				if (o->Target != NULL)
				{
					if (o->Target->Live)
					{
						o->LifeTime = 100.f;
						o->life_time_work = standlimit((int)o->LifeTime);
					}
					else
					{
						DeleteJoint(MODEL_SPEARSKILL, o->Target, 14);
						break;
					}
					o->Position[0] = o->TargetPosition[0] + vDir[0] * 15.0f;
					o->Position[1] = o->TargetPosition[1] + vDir[1] * 15.0f;
					o->Position[2] = o->TargetPosition[2] + vDir[2] * 15.0f;
				}
				break;
			case 15:
				if (o->Target != NULL)
				{
					if (o->Target->Live)
					{
						o->LifeTime = 100.f;
						o->life_time_work = standlimit((int)o->LifeTime);
						Vector(o->Target->Alpha, o->Target->Alpha, o->Target->Alpha, o->Light);
					}
					else
					{
						DeleteJoint(MODEL_SPEARSKILL, o->Target, 15);
						break;
					}
					VectorCopy(o->TargetPosition, o->Position);
				}
				break;
			case 16:
				if (o->Target != NULL)
				{
					o->Position[0] = o->TargetPosition[0] + vDir[0] * 20.0f;
					o->Position[1] = o->TargetPosition[1] + vDir[1] * 20.0f;
					o->Position[2] = 100.0f + o->TargetPosition[2] + vDir[2] * 40.0f;
				}
				break;
			case 17:
				if (o->Target != NULL)
				{
					if (o->Target->Live)
					{
						o->LifeTime = 100.f;
						o->life_time_work = standlimit((int)o->LifeTime);
					}
					else
					{
						DeleteJoint(MODEL_SPEARSKILL, o->Target, 17);
						break;
					}
					VectorCopy(o->TargetPosition, o->Position);
				}
				break;
			}
		}
		break;
	case BITMAP_SMOKE:
		if (o->Target != NULL && o->Target->Live && (o->Target->Type == MODEL_MAYASTONE1 || o->Target->Type == MODEL_MAYASTONE2 || o->Target->Type == MODEL_MAYASTONE3 || o->Target->Type == MODEL_FIRE))
			VectorCopy(o->Target->Position, o->Position);
		break;
	case MODEL_FENRIR_SKILL_THUNDER:
		for (int j = 0; j < o->MaxTails; j++)
		{
			if (o->Target)
			{
				VectorCopy(o->Target->Position, o->TargetPosition);
				o->TargetPosition[2] += (80.f);
			}
			Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 50.f, false);
			o->Direction[0] = (float)(rand() % 1024 - 512) / o->Scale;
			o->Direction[2] = (float)(rand() % 1024 - 512) / o->Scale;
			vec3_t Angle;
			VectorAdd(o->Angle, o->Direction, Angle);
			float Matrix[3][4];
			AngleMatrix(Angle, Matrix);
			CreateTail(o, Matrix);
			if (Distance < o->Velocity * 1.5f)
			{
				if (o->Scale == 50.f)
				{
					CreateParticleSync(BITMAP_ENERGY, o->Position, o->Angle, o->Light);
					vec3_t Position;
					if (rand() % 8 == 0)
					{
						Vector((float)(rand() % 64 - 32), (float)(rand() % 64 - 32), (float)(rand() % 64 - 32), Position);
						VectorAdd(Position, o->TargetPosition, Position);
						CreateParticleSync(BITMAP_SMOKE, o->Position, o->Angle, o->Light);
					}
				}
				break;
			}
			if (o->Scale >= 50.f)
			{
				Luminosity = (float)(rand() % 4 + 4) * 0.04f;
				Vector(Luminosity * 0.4f, Luminosity * 0.4f, Luminosity * 0.4f, Light);
				AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);
			}
			Vector(0.f, -o->Velocity, 0.f, Position);
			VectorRotate(Position, Matrix, p);
			VectorAdd(o->Position, p, o->Position);
		}
		break;
	case BITMAP_BLUR + 1:
	case BITMAP_JOINT_LASER + 1:
		for (int j = 0; j < o->MaxTails; j++)
		{
			if (o->SubType != 2)
			{
				VectorCopy(o->Target->Position, o->TargetPosition);
				o->TargetPosition[2] += (80.f);
			}
			Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 25.f);
			o->Direction[0] += timefac((float)(rand() % 256 - 128) / o->Scale);
			o->Direction[2] += timefac((float)(rand() % 256 - 128) / o->Scale);
			VectorScale(o->Direction, timepow(0.8f), o->Direction);
			vec3_t Angle;
			float Matrix[3][4];
			VectorAdd(o->Angle, o->Direction, Angle);
			AngleMatrix(Angle, Matrix);
			CreateTail(o, Matrix);
			if (Distance <= o->Velocity * 2.f)
			{
				vec3_t Position;
				if (rand() % 2 == 0)
				{
					Vector((float)(rand() % 64 - 32), (float)(rand() % 64 - 32), (float)(rand() % 64 - 32), Position);
					VectorAdd(Position, o->TargetPosition, Position);
					CreateParticleSync(BITMAP_FIRE, o->Position, o->Angle, o->Light);
				}
				break;
			}
			Luminosity = (float)(rand() % 4 + 4) * 0.05f;
			if (o->Type == BITMAP_JOINT_LASER + 1)
			{
				if (o->SubType == 1) Vector(Luminosity * 1.f, Luminosity * .1f, Luminosity * .1f, Light);
				else Vector(Luminosity * 1.f, Luminosity * 0.6f, Luminosity * 0.3f, Light);
			}
			else Vector(Luminosity * 0.f, Luminosity * 0.1f, Luminosity * 0.2f, Light);
			AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);
			Vector(0.f, -o->Velocity, 0.f, Position);
			VectorRotate(Position, Matrix, p);
			interpolatesum(o->Position, p);
		}
		break;
	case BITMAP_JOINT_THUNDER:
		if ((o->SubType == 6 && o->LifeTime > 4) || o->SubType == 8)
			break;
		switch (o->SubType)
		{
		case 4:
		case 5:
			VectorCopy(o->TargetPosition, o->Position);
			if (o->SubType == 4)
			{
				VectorCopy(o->TargetPosition, Position);
				Position[2] += (30.f);
				CreateSprite(BITMAP_SHINY + 1, Position, (float)(rand() % 8 + 8) * 0.2f, o->Light, NULL, (float)(rand() % 360));
			}
			break;
		case 9:
			Position[0] = o->TargetPosition[0] + rand() % 200 - 100;
			Position[1] = o->TargetPosition[1] + rand() % 200 - 100;
			Position[2] = o->TargetPosition[2];
		case 6:
		case 7:
		case 18:
		case 19:
			VectorCopy(o->StartPosition, o->Position);
			break;
		}
		for (int j = 0; j < o->MaxTails; j++)
		{
			if (o->SubType == 15)
				break;
			switch (o->SubType)
			{
			case 0:
			case 1:
			case 2:
			case 16:
			case 21:
			case 27:
			case 28:
			case 33:
				if (o->Target)
				{
					VectorCopy(o->Target->Position, o->TargetPosition);
					o->TargetPosition[2] += (80.f);
				}
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 50.f, false);
				break;
			case 3:
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 50.f, false);
				break;
			case 4:
				Position[0] = o->TargetPosition[0];
				Position[1] = o->TargetPosition[1];
				Position[2] = o->TargetPosition[2] - 300.f;
				Distance = MoveHumming(o->Position, o->Angle, Position, -10, false);
				break;
			case 5:
				Position[0] = o->TargetPosition[0];
				Position[1] = o->TargetPosition[1];
				Position[2] = o->TargetPosition[2] + 600.f;
				Distance = MoveHumming(Position, o->Angle, o->Position, -10, false);
				break;
			case 6:
				VectorCopy(o->Target->Position, o->TargetPosition);
				o->TargetPosition[0] += ((2050.f + rand() % 200));
				o->TargetPosition[1] += ((2050.f + rand() % 200));
				o->TargetPosition[2] -= (10000.f);
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, (float)(rand() % 100 + 50), false);
				break;
			case 7:
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, (float)(rand() % 100 + 50), false);
				break;
			case 9:
				Distance = MoveHumming(o->Position, o->Angle, Position, (float)(rand() % 80 + 60.f), false);
				break;
			case 12:
			{
				BMD* b = gmClientModels->GetModel(o->Target->Type);
				if (b)
				{
					vec3_t Pos1;
					Vector(0.0f, -100.0f, 0.0f, Pos1);
					b->TransformPosition(g_fBoneSave[3], Pos1, o->Position, true);
				}
			}
			break;
			case 18:
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 110.f, false);
				break;
			case 19:
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 25.f + o->Scale, false);
				break;
			case 20:
				o->TargetPosition[2] += (100.f);
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 100.f, false);
				break;
			case 22:
			case 23:
			case 24:
			{
				if (o->Target)
				{
					if (j == 0)
					{
						OBJECT* pSourceObj = o->Target;
						CHARACTER* pTargetChar = gmCharacters->GetCharacter(FindCharacterIndex(o->m_sTargetIndex));
						if (pTargetChar)
						{
							OBJECT* pTargetObj = &pTargetChar->Object;
							vec3_t vRelativePos, vPos, vAngle;
							BMD* pModel = gmClientModels->GetModel(pSourceObj->Type);
							if (pModel)
							{
								Vector(0.f, 0.f, 0.f, vRelativePos);
								if (o->SubType == 22) pModel->TransformPosition(pSourceObj->GetBoneTransform(37), vRelativePos, vPos, true);
								else if (o->SubType == 23) pModel->TransformPosition(pSourceObj->GetBoneTransform(28), vRelativePos, vPos, true);
								else if (o->SubType == 24)
								{
									VectorCopy(pSourceObj->Position, vPos);
									vPos[2] += (80.0f);
								}
								o->Direction[0] = (float)(rand() % 1024 - 512 / o->Scale);
								o->Direction[2] = (float)(rand() % 1024 - 512 / o->Scale);
								VectorAdd(o->Angle, o->Direction, vAngle);
								float fMatrix[3][4];
								AngleMatrix(vAngle, fMatrix);
								CreateTail(o, fMatrix);
								VectorCopy(vPos, o->Position);
								VectorCopy(pTargetObj->Position, o->TargetPosition);
								o->TargetPosition[2] += (80.f);
							}
						}
					}
					Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, o->Velocity, false);
				}
			}
			break;
			case 25:
				if (o->Target)
				{
					VectorCopy(o->Target->Position, o->TargetPosition);
					o->TargetPosition[2] += (80.f);
				}
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 40.f, false);
				break;
			default:
				Distance = MoveHumming(o->Position, o->Angle, o->TargetPosition, 25.f, false);
				break;
			}

			if (o->SubType == 1 || o->SubType == 28)
			{
				o->Direction[0] = (float)(rand() % 256 - 128);
				o->Direction[2] = (float)(rand() % 256 - 128);
			}
			else if (o->SubType == 4) o->Direction[0] = (float)(rand() % 64 - 32);
			else if (o->SubType == 5) o->Direction[0] = (float)(rand() % 32 - 16);
			else if (o->SubType == 6 || o->SubType == 7)
			{
				o->Direction[0] = (float)(rand() % 100 + 20);
				o->Direction[2] = (float)(rand() % 100 + 20);
			}
			else if (o->SubType == 11)
			{
				o->Direction[0] = (float)(rand() % 1024 - 512) * 0.7f / o->Scale;
				o->Direction[2] = (float)(rand() % 1024 - 512) * 0.7f / o->Scale;
			}
			else if (o->SubType == 18)
			{
				o->Direction[0] = (float)(rand() % 64 - 32);
				o->Direction[2] = (float)(rand() % 64 - 32);
			}
			else if (o->SubType == 19)
			{
				o->Direction[0] = (float)(rand() % 1024 - 512) / o->Scale;
				o->Direction[1] = (float)(rand() % 1024 - 512) / o->Scale;
				o->Direction[2] = (float)(rand() % 1024 - 512) / o->Scale;
			}
			else
			{
				o->Direction[0] = (float)(rand() % 1024 - 512) / o->Scale;
				o->Direction[2] = (float)(rand() % 1024 - 512) / o->Scale;
			}

			vec3_t Angle;
			float Matrix[3][4];
			VectorAdd(o->Angle, o->Direction, Angle);
			AngleMatrix(Angle, Matrix);
			CreateTail(o, Matrix);

			if (o->SubType == 3)
			{
				if (Distance > 150)
				{
					o->LifeTime = 0;
					o->life_time_work = standlimit((int)o->LifeTime);
				}
			}
			else if (Distance < o->Velocity * 1.5f && (o->SubType != 6 && o->SubType != 9 && o->SubType != 7 && o->SubType != 18 && o->SubType != 19))
			{
				if (o->Scale == 50.f)
				{
					CreateParticleSync(BITMAP_ENERGY, o->Position, o->Angle, o->Light);
					vec3_t Position;
					if (rand() % 8 == 0)
					{
						Vector((float)(rand() % 64 - 32), (float)(rand() % 64 - 32), (float)(rand() % 64 - 32), Position);
						VectorAdd(Position, o->TargetPosition, Position);
						CreateParticleSync(BITMAP_SMOKE, o->Position, o->Angle, o->Light);
					}
					if (o->SubType == 0 || o->SubType == 27)
					{
						if ((int)WorldTime % 1000 < 500 && rand() % 16 == 0)
						{
							Vector((float)(rand() % 100 - 50), (float)(rand() % 100 - 50), (float)(rand() % 120 - 60), Position);
							VectorAdd(Position, o->TargetPosition, Position);
							CreateJoint(BITMAP_JOINT_THUNDER, Position, o->TargetPosition, o->Angle, 28, o->Target, 6.0f + (float)(rand() % 8), -1, 0, 0, 0, o->Light);
						}
					}
				}
				break;
			}

			if (o->Scale >= 50.f && o->SubType != 4 && o->SubType != 7)
			{
				if (o->SubType == 0 || o->SubType == 11 || o->SubType == 2 || o->SubType == 18 || o->SubType == 27)
				{
					Luminosity = (float)(rand() % 4 + 4) * 0.04f;
					if (o->SubType == 0 || o->SubType == 11 || o->SubType == 18 || o->SubType == 27)
						Vector(Luminosity * 0.1f, Luminosity * 0.1f, Luminosity * 0.5f, Light);
					else
						Vector(Luminosity * 0.4f, Luminosity * 0.1f, Luminosity * 0.1f, Light);

					if (o->SubType == 27) VectorCopy(o->Light, Light);
					AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);
				}
			}

			Vector(0.f, -o->Velocity, 0.f, Position);
			VectorRotate(Position, Matrix, p);
			VectorAdd(o->Position, p, o->Position);
		}

		if (o->SubType == 7 || o->SubType == 18)
			VectorCopy(o->TargetPosition, o->Position);
		else if (o->SubType == 15 && o->LifeTime.duration(2))
		{
			CreateJointFpsChecked(BITMAP_JOINT_THUNDER, o->Position, o->StartPosition, o->Angle, 0, NULL, 50.f);
			CreateJointFpsChecked(BITMAP_JOINT_THUNDER, o->Position, o->StartPosition, o->Angle, 0, NULL, 10.f);
			CreateParticleFpsChecked(BITMAP_ENERGY, o->Position, o->Angle, Light);

			vec3_t Angle;
			VectorCopy(o->StartPosition, Position);
			Position[2] += (100.f);

			for (int i = 0; i < o->MultiUse; ++i)
			{
				if ((i % 15) == 0)
				{
					CHARACTER* tc = gmCharacters->GetCharacter(o->TargetIndex[i / 15]);
					OBJECT* to = &tc->Object;
					if (to->Live && tc->Dead == 0 && to->Kind == KIND_MONSTER && to->Visible)
					{
						VectorCopy(to->Position, o->TargetPosition);
						VectorCopy(o->Angle, Angle);
						o->TargetPosition[2] += (100.f);
						Angle[2] = CreateAngle(o->Position[0], o->Position[1], o->TargetPosition[0], o->TargetPosition[1]);
						CreateJointFpsChecked(BITMAP_JOINT_THUNDER, Position, o->TargetPosition, Angle, 0, NULL, 50.f);
						CreateJointFpsChecked(BITMAP_JOINT_THUNDER, Position, o->TargetPosition, Angle, 0, NULL, 10.f);
						VectorCopy(o->TargetPosition, Position);
					}
				}
			}
			if (o->MultiUse < o->Weapon)
			{
				if (o->LifeTime.duration(2)) o->MultiUse++;
			}
		}
		break;
	case BITMAP_JOINT_THUNDER + 1:
		if (o->SubType == 0)
		{
			if (o->LifeTime > 15)
			{
				Position[0] = o->TargetPosition[0] + rand() % 200 - 100;
				Position[1] = o->TargetPosition[1] + rand() % 100 - 50;
				Position[2] = o->TargetPosition[2];
				VectorCopy(o->StartPosition, o->Position);

				for (int j = 0; j < o->MaxTails; j++)
				{
					Distance = MoveHumming(o->Position, o->Angle, Position, (float)(rand() % 80 + 60.f), false);
					o->Direction[0] = (float)(rand() % 1400 - 700) / o->Scale;
					o->Direction[2] = (float)(rand() % 1400 - 700) / o->Scale;
					vec3_t Angle;
					VectorAdd(o->Angle, o->Direction, Angle);
					float Matrix[3][4];
					AngleMatrix(Angle, Matrix);
					CreateTail(o, Matrix);
					Vector(0.f, -o->Velocity, 0.f, p);
					vec3_t vTempPos;
					VectorCopy(p, vTempPos);
					VectorRotate(vTempPos, Matrix, p);
					VectorAdd(o->Position, p, o->Position);
				}
			}
			else o->Light[2] -= timefac(10.12f);
		}
		else if (o->SubType == 1 || o->SubType == 2 || o->SubType == 3 || o->SubType == 5 || o->SubType == 6 || o->SubType == 7)
		{
			VectorCopy(o->StartPosition, o->Position);
			AngleMatrix(o->Angle, Matrix);
			for (int i = 0; i < o->MaxTails - 5; ++i)
			{
				if (o->SubType == 6)
				{
					o->Position[0] += (rand() % 20 - 10);
					o->Position[1] += (rand() % 20 - 10);
					o->Position[2] -= (13.f);
				}
				else
				{
					o->Position[0] += (rand() % 20 - 10);
					o->Position[1] += (rand() % 20 - 10);
					if (o->SubType == 7) o->Position[2] -= (20.0f);
					else o->Position[2] -= (16.f);
				}
				CreateTail(o, Matrix);
			}
			VectorSubtract(o->TargetPosition, o->Position, Position);
			VectorScale(Position, 0.2f, Position);
			for (int i = o->MaxTails - 5; i < o->MaxTails - 1; ++i)
			{
				VectorAdd(o->Position, Position, o->Position);
				o->Position[0] += (rand() % 20 - 10);
				o->Position[1] += (rand() % 20 - 10);
				CreateTail(o, Matrix);
			}
			VectorCopy(o->TargetPosition, o->Position);
			CreateTail(o, Matrix);
			if (o->LifeTime < 4)
			{
				{
					const double timepowFactor = timepow(1.2f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
			if (o->SubType == 2)
			{
				Vector(o->Light[0] * 0.5f, o->Light[1] * 0.6f, o->Light[2], Light);
				CreateSprite(BITMAP_SHINY + 1, o->TargetPosition, 1.5f, Light, NULL, (float)((rand() % 360)));
				CreateSprite(BITMAP_SHINY + 1, o->TargetPosition, 1.5f, Light, NULL, (float)((rand() % 360)));
				CreateParticleSync(BITMAP_TRUE_BLUE, o->TargetPosition, o->Angle, Light);
			}
			else if (o->SubType == 3)
			{
				Vector(o->Light[0] * 0.5f, o->Light[1] * 0.6f, o->Light[2], Light);
				CreateEffectSync(MODEL_ICE, o->TargetPosition, o->Angle, Light);
			}
			else if (o->SubType == 6)
			{
				o->TargetPosition[2] = RequestTerrainHeight(o->TargetPosition[0], o->TargetPosition[1]) + 30.f;
				CreateParticleSync(BITMAP_TRUE_BLUE, o->TargetPosition, o->Angle, Light, 0, 2.0f);
			}
		}
		else if (o->SubType == 4)
		{
			if (o->Target != NULL)
			{
				VectorCopy(o->Target->Position, o->Position);
				AngleMatrix(o->Angle, Matrix);
				VectorSubtract(o->TargetPosition, o->Position, Position);
				VectorScale(Position, o->StartPosition[0], Position);
				for (int i = 0; i < o->TargetIndex[0]; ++i)
				{
					CreateTail(o, Matrix);
					VectorAdd(o->Position, Position, o->Position);
					o->Position[0] += (rand() % 20 - 10);
					o->Position[1] += (rand() % 20 - 10);
					o->Position[2] += (rand() % 20 - 10);
				}
				VectorSubtract(o->TargetPosition, o->Position, Position);
				VectorScale(Position, o->StartPosition[1], Position);
				for (int i = o->TargetIndex[0]; i < o->TargetIndex[1]; ++i)
				{
					VectorAdd(o->Position, Position, o->Position);
					CreateTail(o, Matrix);
				}
				VectorCopy(o->TargetPosition, o->Position);
				CreateTail(o, Matrix);
				CreateSprite(BITMAP_SHINY + 1, o->TargetPosition, 1.5f, o->Light, NULL, (float)((rand() % 360)));
				CreateSprite(BITMAP_SHINY + 1, o->TargetPosition, 1.5f, o->Light, NULL, (float)((rand() % 360)));
				if (o->LifeTime < 8)
				{
					{
						const double timepowFactor = timepow(1.4f);
						o->Light[0] /= timepowFactor;
						o->Light[1] /= timepowFactor;
						o->Light[2] /= timepowFactor;
					}
				}
			}
			else o->Live = false;
		}
		else if (o->SubType == 8)
		{
			VectorCopy(o->StartPosition, o->Position);
			AngleMatrix(o->Angle, Matrix);
			for (int i = 0; i < o->MaxTails - 5; ++i)
			{
				o->Position[0] += (rand() % 10 - 5);
				o->Position[1] += (rand() % 10 - 5);
				o->Position[2] -= (20.0f);
				CreateTail(o, Matrix);
			}
			VectorSubtract(o->TargetPosition, o->Position, Position);
			VectorScale(Position, 0.2f, Position);
			for (int i = o->MaxTails - 5; i < o->MaxTails - 1; ++i)
			{
				VectorAdd(o->Position, Position, o->Position);
				o->Position[0] += (rand() % 10 - 5);
				o->Position[1] += (rand() % 10 - 5);
				CreateTail(o, Matrix);
			}
			VectorCopy(o->TargetPosition, o->Position);
			CreateTail(o, Matrix);
			if (o->LifeTime < 4)
			{
				{
					const double timepowFactor = timepow(1.2f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
		}
		else if (o->SubType == 9)
		{
			VectorCopy(o->StartPosition, o->Position);
			AngleMatrix(o->Angle, Matrix);
			for (int i = 0; i < o->MaxTails - 5; ++i)
			{
				o->Position[0] += (21.0f);
				CreateTail(o, Matrix);
			}
			VectorSubtract(o->TargetPosition, o->Position, Position);
			VectorScale(Position, 0.2f, Position);
			for (int i = o->MaxTails - 5; i < o->MaxTails - 1; ++i)
			{
				VectorAdd(o->Position, Position, o->Position);
				o->Position[1] += (rand() % 20 - 10);
				o->Position[2] += (rand() % 20 - 10);
				CreateTail(o, Matrix);
			}
			VectorCopy(o->TargetPosition, o->Position);
			CreateTail(o, Matrix);
			if (o->LifeTime < 4)
			{
				{
					const double timepowFactor = timepow(1.2f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
		}
		else if (o->SubType == 10)
		{
			VectorCopy(o->StartPosition, o->Position);
			AngleMatrix(o->Angle, Matrix);
			for (int i = 0; i < o->MaxTails - 5; ++i)
			{
				o->Position[1] += (20.0f);
				CreateTail(o, Matrix);
			}
			VectorSubtract(o->TargetPosition, o->Position, Position);
			VectorScale(Position, 0.2f, Position);
			for (int i = o->MaxTails - 5; i < o->MaxTails - 1; ++i)
			{
				VectorAdd(o->Position, Position, o->Position);
				o->Position[0] += (rand() % 20 - 10);
				o->Position[2] += (rand() % 20 - 10);
				CreateTail(o, Matrix);
			}
			VectorCopy(o->TargetPosition, o->Position);
			CreateTail(o, Matrix);
			if (o->LifeTime < 4)
			{
				{
					const double timepowFactor = timepow(1.2f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
		}
		else if (o->SubType == 11)
		{
			vec3_t p1, p2;
			VectorCopy(o->StartPosition, o->Position);
			Vector(0.f, o->Scale / 1.3f, 0.f, p1);
			AngleMatrix(o->Angle, Matrix);
			VectorRotate(p1, Matrix, p2);
			for (int i = 0; i < o->MaxTails - 5; i++)
			{
				VectorAdd(o->Position, p2, o->Position);
				CreateTail(o, Matrix);
				VectorCopy(o->Position, o->TargetPosition);
			}
			VectorCopy(o->StartPosition, o->Position);
			for (int i = 0; i < o->MaxTails - 5; i++)
			{
				VectorAdd(o->Position, p2, o->Position);
				int iScale = (int)(o->Scale / 8.0f);
				o->Position[0] += (rand() % (iScale * 2) - iScale);
				o->Position[1] += (rand() % (iScale * 2) - iScale);
				o->Position[2] += (rand() % (iScale * 2) - iScale);
				CreateTail(o, Matrix);
			}
			VectorCopy(o->TargetPosition, o->Position);
			CreateTail(o, Matrix);
		}
		else if (o->SubType == 12)
		{
			VectorCopy(o->StartPosition, o->Position);
			AngleMatrix(o->Angle, Matrix);
			for (int i = 0; i < o->MaxTails - 1; ++i)
			{
				int iScale = (int)(o->Scale / 5.0f);
				o->Position[0] += (rand() % (iScale * 2) - iScale);
				o->Position[1] += (rand() % (iScale * 2) - iScale);
				o->Position[2] += (rand() % (iScale * 2) - iScale);
				CreateTail(o, Matrix);
				VectorSubtract(o->TargetPosition, o->Position, Position);
				VectorScale(Position, 0.08f, Position);
				VectorAdd(o->Position, Position, o->Position);
			}
			VectorCopy(o->TargetPosition, o->Position);
			CreateTail(o, Matrix);
		}
		else if (o->SubType == 0 || o->SubType == 2 || o->SubType == 3 || o->SubType == 4 || o->SubType == 5 || o->SubType == 6 || o->SubType == 8 || o->SubType == 9 || o->SubType == 10)
		{
			if (o->LifeTime <= 10) o->m_bCreateTails = false;
			else o->m_bCreateTails = true;
		}
		break;
	case BITMAP_SPARK + 1:
		if (o->SubType == 0)
		{
			o->Direction[2] += timefac(5.f);
			o->Position[0] = o->TargetPosition[0];
			o->Position[1] = o->TargetPosition[1];
			o->Position[2] += timefac(o->Direction[2]);
		}
		if (o->SubType == 1)
		{
			o->Velocity += timefac(0.1f);
			o->Light[0] /= timepow(1.1f);
			o->Light[1] = o->Light[0];
			o->Light[2] = o->Light[0];
		}
		else if (o->LifeTime < 5)
		{
			{
				const double timepowFactor = timepow(1.3f);
				o->Light[0] /= timepowFactor;
				o->Light[1] /= timepowFactor;
				o->Light[2] /= timepowFactor;
			}
		}
		break;
	case BITMAP_FLARE:
	case BITMAP_FLARE_BLUE:
		if (o->SubType == 0 || o->SubType == 10 || o->SubType == 18)
		{
			float count;
			if (o->PKKey != -1) count = (o->Direction[1] + (double)o->LifeTime) / (float)(o->PKKey);
			else if (o->SubType == 18)
			{
				count = (o->Direction[1] + ((double)o->LifeTime * 2)) * 0.1f;
				if (o->Skill == 1) count *= timepow(-1);
			}
			else count = (o->Direction[1] + (double)o->LifeTime) * 0.1f;
			o->Position[0] = o->TargetPosition[0] + cosf(count) * o->Velocity;
			o->Position[1] = o->TargetPosition[1] - sinf(count) * o->Velocity;
			if (o->SubType == 0) o->Position[2] += (timefac(o->Direction[2]));
			else if (o->SubType == 10) o->Position[2] -= (timefac(o->Direction[2]));
			else if (o->SubType == 18)
			{
				o->Position[2] += (timefac(o->Direction[2] * 1.1f));
				o->Velocity += (timefac(0.1f));
				o->Scale += (timefac(0.2f));
			}
		}
		else if (o->SubType == 20)
		{
			if (o->Target == NULL) { o->Live = false; break; }
			BMD* b = gmClientModels->GetModel(o->Target->Type);
			if (b)
			{
				vec3_t p;
				Vector(0.0f, 0.0f, 0.0f, p);
				b->TransformPosition(o->Target->BoneTransform[33], p, o->Position, true);
			}
		}
		else if (o->SubType == 14 || o->SubType == 15)
		{
			if (o->Target != NULL)
			{
				float count = o->Direction[1] * (0.1f);
				if (o->SubType == 15) count *= (-1);
				o->Position[0] = o->TargetPosition[0] + cosf(count) * o->Velocity;
				o->Position[1] = o->TargetPosition[1] - sinf(count) * o->Velocity;
				o->Position[2] += timefac(o->Direction[2]);
				if (o->LifeTime < 20) o->Velocity += (timefac(5.f));
				o->Scale += (timefac(1));
				o->Direction[1] += (timefac(4));
				o->Direction[2] += (timefac((rand() % 200 + 200) / 100.f));
			}
		}
		else if (o->SubType == 2 || o->SubType == 24 || o->SubType == 50 || o->SubType == 51)
		{
			if (o->SubType == 51)
			{
				o->Direction[2] += (timefac(10.f));
				o->Position[0] = o->TargetPosition[0];
				o->Position[1] = o->TargetPosition[1];
				o->Position[2] += timefac(o->Direction[2]);
			}
			if (o->LifeTime <= 25 || o->SubType == 50)
			{
				o->Direction[2] += (timefac(5.f));
				o->Position[0] = o->TargetPosition[0];
				o->Position[1] = o->TargetPosition[1];
				o->Position[2] += timefac(o->Direction[2]);
			}
		}
		else if (o->SubType == 41)
		{
			if (o->LifeTime <= 20)
			{
				o->Direction[2] += (timefac(1.f));
				o->Position[0] = o->TargetPosition[0];
				o->Position[1] = o->TargetPosition[1];
				o->Position[2] += (o->Direction[2]);
				{
					const double timepowFactor = (timepow(1.1f));
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
			AddTerrainLight(o->Position[0], o->Position[1], o->Light, 1, PrimaryTerrainLight);
		}
		else if (o->SubType == 42)
		{
			o->Angle[2] += timefac(15.f);
			if (o->Target->Live)
			{
				o->LifeTime = 100.f;
				o->life_time_work = standlimit((int)o->LifeTime);
			}
			else { DeleteJoint(BITMAP_FLARE, o->Target, 42); break; }
			AngleMatrix(o->Angle, Matrix);
			VectorRotate(o->Direction, Matrix, Position);
			VectorAdd(o->StartPosition, Position, o->Position);
			int tBias = rand() % 100;
			if (((int)o->Angle[2] % 45 == 0) && tBias <= 50)
			{
				vec3_t Angle;
				Vector(0.f, 0.f, 0.f, Angle);
				CreateJointFpsChecked(BITMAP_FLARE, o->Position, o->Position, Angle, 41, NULL, o->Scale);
			}
			AddTerrainLight(o->TargetPosition[0], o->TargetPosition[1], o->Light, 2, PrimaryTerrainLight);
		}
		else if (o->SubType == 19)
		{
			if (o->LifeTime <= 25)
			{
				o->Direction[2] -= timefac(5.f);
				o->Position[0] = o->TargetPosition[0];
				o->Position[1] = o->TargetPosition[1];
				o->Position[2] += timefac(o->Direction[2]);
			}
		}
		else if (o->SubType == 40)
		{
			static int lMax = (int)o->LifeTime;
			int radious = 50.f;
			vec3_t vPos, backPos;
			o->m_bCreateTails = false;
			if (o->NumTails != 0) o->NumTails = 0;
			VectorCopy(o->Position, backPos);
			for (int i = 0; i < MAX_TAILS; ++i)
			{
				float theta = i * Q_PI / 6;
				float rCos = radious * cosf(theta);
				float rSin = radious * sinf(theta);
				vPos[0] = rCos * cosf((90.f - o->Angle[2]) * Q_PI / 180.f);
				vPos[1] = rCos * sinf((90.f - o->Angle[2]) * Q_PI / 180.f);
				vPos[2] = rSin;
				o->TargetPosition[0] += (o->Direction[0] * (lMax - o->LifeTime._runvalue));
				o->TargetPosition[1] += (o->Direction[1] * (lMax - o->LifeTime._runvalue));
				VectorAdd(o->TargetPosition, vPos, o->Position);
				AngleMatrix(o->Angle, Matrix);
				CreateTail(o, Matrix);
			}
			VectorCopy(backPos, o->Position);
			o->Position[0] += (timefac(o->Direction[0] * 12));
			o->Position[1] += (timefac(o->Direction[1] * 12));
			VectorCopy(o->Position, o->TargetPosition);
			o->Scale *= timepow(1.1f);
			o->Light[0] = 0.5f + (float)(rand() % 64) / 255;
			o->Light[1] = 0.5f + (float)(rand() % 64) / 255;
			o->Light[2] = 0.5f + (float)(rand() % 128) / 255;
		}
		else if (o->SubType == 4 || o->SubType == 6 || o->SubType == 12)
		{
			float count;
			vec3_t vPos;
			if (o->SubType == 6)
			{
				if (o->Type == BITMAP_FLARE_BLUE) count = (o->Direction[0] + (o->LifeTime._runvalue * 0.8f));
				else count = (o->Direction[0] + (o->LifeTime._runvalue * 0.5f));
				vPos[0] = -cosf(count) * ((float)max(o->LifeTime, 1) * 2.f);
				vPos[1] = sinf(count) * ((float)max(o->LifeTime, 1) * 2.f);
			}
			else if (o->SubType == 12)
			{
				count = (o->Direction[0] + (double)o->LifeTime) * 0.1f * gsteady_clock->GetNormalizerFps();
				vPos[0] = -cosf(count) * (40.0f * .65f);
				vPos[1] = sinf(count) * (40.0f * .65f) - (float)(90 - (double)o->LifeTime) * 0.3f;
			}
			else
			{
				count = (o->Direction[0] + (double)o->LifeTime) * 0.1f;
				vPos[0] = -cosf(count) * ((float)max((double)o->LifeTime + 40, 10) * .65f);
				vPos[1] = sinf(count) * ((float)max((double)o->LifeTime + 40, 10) * .65f);
			}
			vPos[2] = 0.0f;
			o->TargetPosition[0] += timefac(o->Direction[1]);
			o->TargetPosition[1] += timefac(o->Direction[2]);
			o->Position[0] = vPos[0] * sinf((90.0f - o->Angle[2]) * Q_PI / 180.0f) + o->TargetPosition[0];
			o->Position[1] = vPos[0] * cosf((90.0f - o->Angle[2]) * Q_PI / 180.0f) + o->TargetPosition[1];
			o->Position[2] = vPos[1] + o->TargetPosition[2];
		}
		else if (o->SubType == 5)
		{
			o->Direction[2] -= timefac(60.f);
			o->Position[0] = o->TargetPosition[0];
			o->Position[1] = o->TargetPosition[1];
			o->Position[2] += timefac(o->Direction[2]);
			o->Scale = rand() % 4 + 6.f;
		}
		else if (o->SubType == 7 || o->SubType == 11 || o->SubType == 25 || o->SubType == 45 || o->SubType == 46 || o->SubType == 47)
		{
			if (o->SubType == 11 || o->SubType == 25)
			{
				if (o->Target->Live == false)
				{
					o->Live = 0;
					o->LifeTime = -1;
					o->life_time_work = -1;
					break;
				}
			}
			double iFrame = gsteady_clock->GetDeltAccumulated();
			iFrame = ((iIndex % 2) ? iFrame : -iFrame) + iIndex * 53731;
			vec3_t vDir, vDirTemp;
			float fSpeed[3] = { 0.048, 0.0613, 0.1113 };
			if (o->SubType == 11)
			{
				fSpeed[0] *= 1.5f;
				fSpeed[1] *= 1.5f;
				fSpeed[2] *= 1.5f;
			}
			vDirTemp[0] = cosf((float)iFrame * fSpeed[1]) * sinf((float)(iFrame + 55555) * fSpeed[0]);
			vDirTemp[1] = sinf((float)iFrame * fSpeed[1]) * sinf((float)(iFrame + 55555) * fSpeed[0]);
			vDirTemp[2] = cosf((float)(iFrame + 55555) * fSpeed[0]);
			float fSinAdd = sinf(((float)(iFrame + 11111) * fSpeed[2]));
			float fCosAdd = cosf(((float)(iFrame + 11111) * fSpeed[2]));
			vDir[2] = vDirTemp[0];
			vDir[1] = fSinAdd * vDirTemp[1] + fCosAdd * vDirTemp[2];
			vDir[0] = fCosAdd * vDirTemp[1] - fSinAdd * vDirTemp[2];

			float fPos;
			float fLife = (float)o->LifeTime * 40.f / 30.f;
			if (o->SubType == 11 || o->SubType == 25)
			{
				if (fLife < 20.f) fPos = fLife * 4.f;
				else fPos = fLife * 1.0f + 60.f;
			}
			else
			{
				if (fLife < 10.f) fPos = fLife * 7.0f;
				else fPos = fLife * 1.0f + 60.f;
			}
			fPos = fPos / (float)(30 + o->MultiUse) * 30.f;
			if (o->LifeTime == 30) PlayBuffer(SOUND_METEORITE01);
			float fCircle;
			if (o->SubType == 11 || o->SubType == 25)
				fCircle = min(max(0.f, fLife - 10) * 5.f, 150.f);
			else
				fCircle = min(max(0.f, 40.f - fLife) * 15.f, 150.f);
			o->Position[0] = o->TargetPosition[0] + vDir[0] * fCircle;
			o->Position[1] = o->TargetPosition[1] + vDir[1] * fCircle;
			o->Position[2] = o->TargetPosition[2] + vDir[2] * fCircle;
			float fLastTarget;
			for (int k = 0; k < 3; ++k)
			{
				if (o->SubType == 11 || o->SubType == 25)
					fLastTarget = (100.f - fPos) * (o->Target->StartPosition[k] + 25.f * cosf((float)(iIndex * 51231 + k * 3711 + iFrame / 10) * 0.01f));
				else
					fLastTarget = (100.f - fPos) * (o->Target->Position[k] + 25.f * cosf((float)(iIndex * 51231 + k * 3711 + iFrame / 10) * 0.01f));
				o->Position[k] = (fPos * o->Position[k] + fLastTarget) * 0.01f;
			}
			if (o->SubType != 11 && o->SubType != 25) o->Position[2] += (100.0f);
			vec3_t Light = { 0.5f, 0.5f, 1.0f };
			if (o->SubType == 11)
			{
				Vector(0.3f, 0.3f, 0.5f, Light);
				if (o->Skill == 1)
				{
					VectorCopy(o->Position, o->Target->Position);
					CheckClientArrow(o->Target);
				}
			}
			if (o->SubType == 25)
			{
				Vector(0.9f, 0.4f, 0.6f, Light);
				if (o->Skill == 1)
				{
					VectorCopy(o->Position, o->Target->Position);
					CheckClientArrow(o->Target);
				}
			}
			if (o->SubType == 45 && o->LifeTime <= 1)
			{
				CreateEffectSync(MODEL_CHANGE_UP_EFF, o->Target->Position, o->Target->Angle, o->Target->Light, 1, o->Target);
				CreateEffectSync(MODEL_CHANGE_UP_CYLINDER, o->Target->Position, o->Target->Angle, o->Target->Light, 1, o->Target);
			}
			if (o->SubType != 47)
			{
				CreateSprite(BITMAP_SHINY + 1, o->Position, (float)(rand() % 2 + 8) * 0.10f, Light, o->Target, (float)(rand() % 360));
				CreateSprite(BITMAP_LIGHT, o->Position, (float)(rand() % 2 + 8) * 0.18f, Light, o->Target, (float)(rand() % 360));
			}
			if (o->SubType != 11 && o->LifeTime == 1 && o->SubType != 45 && o->SubType != 46 && o->SubType != 47)
			{
				vec3_t Angle = { 0.0f, 0.0f, 0.0f };
				vec3_t Light = { 1.f, 1.f, 1.f };
				CreateParticleFpsChecked(BITMAP_EXPLOTION, o->Position, Angle, Light, 1, 0.6f);
			}
		}
		else if (o->SubType == 8)
		{
			Vector(0.f, -50.f, 0.f, p);
			AngleMatrix(o->TargetPosition, Matrix);
			VectorRotate(p, Matrix, Position);
			VectorAdd(o->StartPosition, Position, o->Position);
			AngleMatrix(o->Angle, Matrix);
			o->TargetPosition[2] += timefac(10.f);
		}
		else if (o->SubType == 9)
		{
			AngleMatrix(o->Angle, Matrix);
			for (int i = 0; i < o->MaxTails; i++)
			{
				VectorAdd(o->Position, o->StartPosition, o->Position);
				CreateTail(o, Matrix);
			}
		}
		else if (o->SubType == 13)
		{
			if (o->LifeTime <= 25)
			{
				o->Direction[2] += timefac(1.f);
				o->Position[0] = o->TargetPosition[0];
				o->Position[1] = o->TargetPosition[1];
				o->Position[2] += timefac(o->Direction[2]);
			}
		}
		else if (o->SubType == 17)
		{
			if (((o->Target->CurrentAction >= PLAYER_WALK_MALE) ||
				(o->Target->CurrentAction >= PLAYER_HIT_SKILL_SWORD1 && o->Target->CurrentAction <= PLAYER_HIT_SKILL_SWORD5)
				&& (o->Target->CurrentAction != PLAYER_RAGE_UNI_STOP_ONE_RIGHT)))
				o->LifeTime -= (timefac(10));
			else
			{
				o->Direction[0] += timefac(sinf(rand() % 360 * 0.1f) * 4.f);
				o->Direction[1] += timefac(cosf(rand() % 360 * 0.1f) * 4.f);
				o->Direction[2] += timefac(o->Velocity);
				o->Position[0] = o->TargetPosition[0] + o->Direction[0];
				o->Position[1] = o->TargetPosition[1] + o->Direction[1];
				o->Position[2] = o->TargetPosition[2] + o->Direction[2];
			}
			if (o->LifeTime < 12)
			{
				{
					const double timepowFactor = timepow(1.3f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
		}
		else if (o->SubType == 16 && o->Target != NULL)
		{
			VectorSubtract(o->TargetPosition, o->Target->Position, Position);
			VectorCopy(o->Target->Position, o->TargetPosition);
			for (int j = o->NumTails - 1; j >= 0; j--)
			{
				for (int k = 0; k < 4; k++)
					VectorSubtract(o->Tails[j][k], Position, o->Tails[j][k]);
			}
			if (o->LifeTime < 20)
			{
				{
					const double timepowFactor = timepow(1.1f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
			else if (o->LifeTime < 40)
			{
				o->Light[0] = 0.25f;
				o->Light[1] = 0.25f;
				o->Light[2] = 0.25f;
			}
			else
			{
				{
					const double timepowFactor = timepow(1.04f);
					o->Light[0] *= timepowFactor;
					o->Light[1] *= timepowFactor;
					o->Light[2] *= timepowFactor;
				}
			}
		}
		else if (o->SubType == 23)
		{
			if (o->LifeTime < 20)
			{
				o->Velocity = 200.f;
				if (o->LifeTime < 8.f)
				{
					o->Velocity = 0.f;
					AngleMatrix(o->HeadAngle, Matrix);
					CreateTail(o, Matrix);
				}
				else
				{
					for (float i = 0; i < o->Direction[2]; ++i)
					{
						o->Direction[1] += timefac(1.5f);
						switch ((int)o->MultiUse)
						{
						case 0: o->HeadAngle[0] += timefac(3.f); o->HeadAngle[2] -= timefac(o->Direction[1]); break;
						case 1: o->HeadAngle[0] -= timefac(3.f); o->HeadAngle[2] -= timefac(o->Direction[1]); break;
						case 2: o->HeadAngle[0] += timefac(3.f); o->HeadAngle[2] += timefac(o->Direction[1]); break;
						case 3: o->HeadAngle[0] -= timefac(3.f); o->HeadAngle[2] += timefac(o->Direction[1]); break;
						case 4: o->HeadAngle[2] -= timefac(o->Direction[1]); break;
						case 5: o->HeadAngle[0] -= timefac(o->Direction[1]); break;
						}
						if (o->Direction[1] > 15.f) o->Direction[1] = 15.f;

						AngleMatrix(o->HeadAngle, Matrix);
						Vector(0.f, -o->Velocity, 0.f, p);
						VectorRotate(p, Matrix, Position);
						VectorAdd(o->StartPosition, Position, o->Position);
						CreateTail(o, Matrix);
						if (o->NumTails >= o->MaxTails - 1)
						{
							o->Velocity = 0.f;
							break;
						}
					}
					o->Direction[2] += timefac(4.f);
				}
			}
		}
		else if (o->SubType == 43)
		{
			if (o->Target->Live)
			{
				o->LifeTime = 100.f;
				o->life_time_work = standlimit((int)o->LifeTime);
				if (rand() % 3 == 0)
				{
					VectorCopy(o->Target->Position, o->Position);
					o->Position[2] += timefac(30.f);
					o->Position[0] += timefac((rand() % 60 - 30));
					o->Position[1] += timefac((rand() % 60 - 30));
					CreateJointSync(BITMAP_FLARE, o->Position, o->Position, o->Angle, 44, o->Target, o->Scale, 0, 0, 0, 0, o->Light);
				}
			}
			else
			{
				DeleteJoint(BITMAP_FLARE, o->Target, 43);
				break;
			}
		}
		else if (o->SubType == 44)
		{
			if (o->Target->Live == false)
			{
				o->Live = false;
				break;
			}
			else
			{
				if (o->LifeTime <= 20)
				{
					o->Direction[2] += timefac(1.0f);
					o->Position[0] = o->TargetPosition[0];
					o->Position[1] = o->TargetPosition[1];
					o->Position[2] += (o->Direction[2]);
					{
						const double timepowFactor = timepow(1.05f);
						o->Light[0] /= timepowFactor;
						o->Light[1] /= timepowFactor;
						o->Light[2] /= timepowFactor;
					}
					CreateSprite(BITMAP_PIN_LIGHT, o->Position, 1.5f, o->Light, NULL);
					CreateSprite(BITMAP_PIN_LIGHT, o->Position, 0.5f, o->Light, NULL);
					if (o->Position[2] >= 400.f) o->Live = false;
				}
			}
		}
		if (o->SubType != 5 && o->SubType != 7 && o->SubType != 11 || (o->SubType == 14 || o->SubType == 15 || o->SubType == 16))
		{
			if (o->LifeTime < 10)
			{
				{
					const double timepowFactor = timepow(1.3f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
		}
		if ((o->SubType == 0 || o->SubType == 10 || o->SubType == 18) && o->Scale < 40.f)
		{
			if (((o->Target->CurrentAction >= PLAYER_WALK_MALE && o->Target->CurrentAction <= PLAYER_RUN_RIDE_WEAPON) ||
				(o->Target->CurrentAction >= PLAYER_HIT_SKILL_SWORD1 && o->Target->CurrentAction <= PLAYER_HIT_SKILL_SWORD5)
				|| (o->Target->CurrentAction == PLAYER_RAGE_UNI_RUN || o->Target->CurrentAction == PLAYER_RAGE_UNI_RUN_ONE_RIGHT)))
			{
				o->SubType = 1;
				o->m_bCreateTails = false;
				o->LifeTime = (double)min(10, (double)o->LifeTime);
				o->life_time_work = standlimit((int)o->LifeTime);
			}
		}
		break;
	case BITMAP_FLARE + 1:
		if (o->SubType == 5)
		{
			if (o->LifeTime >= 25)
			{
				o->Angle[2] -= timefac(10.f);
				o->Position[2] += timefac(2.5f);
			}
			else
			{
				o->Velocity += timefac(5.f);
				if (o->Velocity >= 30.f) o->Velocity = 30.f;
				float fOldAngle = o->Angle[2];
				VectorCopy(o->TargetPosition, Position);
				Distance = MoveHumming(o->Position, o->Angle, Position, o->Velocity);
				if (Distance <= 70.0f && fabs(fOldAngle - o->Angle[2]) > 20.0f)
				{
					if (o->Velocity >= 20.f) o->Velocity -= timefac(5.f);
				}
				if (o->LifeTime < 10)
				{
					o->Light[0] /= timepow(1.2f);
					o->Light[1] = o->Light[0];
					o->Light[2] = o->Light[0];
				}
			}
			Luminosity = (float)(rand() % 4 + 8) * 0.03f;
			Vector(Luminosity * 0.4f, Luminosity * 0.8f, Luminosity * 0.4f, Light);
			AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);
		}
		else if (o->SubType == 16)
		{
			if (o->LifeTime >= 25)
			{
				o->Angle[2] -= timefac(10.f);
				o->Position[2] += timefac(2.5f);
			}
			else
			{
				o->Velocity += timefac(5.f);
				if (o->Velocity >= 30.f) o->Velocity = 30.f;
				float fOldAngle = o->Angle[2];
				VectorCopy(o->Target->Position, Position);
				Distance = MoveHumming(o->Position, o->Angle, Position, o->Velocity);
				if (Distance <= 70.0f && fabs(fOldAngle - o->Angle[2]) > 20.0f)
				{
					if (o->Velocity >= 20.f) o->Velocity -= timefac(10.f);
				}
				if (o->LifeTime < 10)
				{
					o->Light[0] /= timepow(1.2f);
					o->Light[1] = o->Light[0];
					o->Light[2] = o->Light[0];
				}
			}
			Luminosity = 1.f;
			Vector(Luminosity * 1.0f, Luminosity * 1.0f, Luminosity * 1.0f, Light);
			AddTerrainLight(o->Position[0], o->Position[1], Light, 1, PrimaryTerrainLight);
		}
		else if (o->SubType == 6)
		{
			if (o->Target != NULL)
			{
				if (o->LifeTime >= 30)
				{
					o->Angle[2] -= timefac(10.f);
					o->Position[2] += timefac(2.5f);
				}
				o->Velocity += timefac(5.f);
				if (o->Velocity >= 30.f) o->Velocity = 30.f;
				float fOldAngle = o->Angle[2];
				VectorCopy(o->Target->Position, Position);
				Position[2] += timefac(150.f);
				Distance = MoveHumming(o->Position, o->Angle, Position, o->Velocity);
				if (Distance <= 70.0f && fabs(fOldAngle - o->Angle[2]) > 20.0f)
				{
					if (o->Velocity >= 20.f) o->Velocity -= timefac(10.f);
				}
				if (o->LifeTime < 15)
				{
					o->Light[0] /= timepow(1.2f);
					o->Light[1] = o->Light[0];
					o->Light[2] = o->Light[0];
				}
				Luminosity = (float)(rand() % 4 + 8) * 0.03f;
				Vector(Luminosity * 0.4f, Luminosity, Luminosity * 0.8f, Light);
				AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);
			}
			else o->Live = false;
		}
		else if (o->SubType == 7)
		{
			o->Position[0] = o->StartPosition[0] + sinf(o->LifeTime._runvalue / 2.5f) * o->Direction[0];
			o->Position[1] = o->StartPosition[1];
			o->Position[2] += timefac(o->Velocity);
			o->Velocity -= timefac(0.1f);
			o->Direction[0] -= timefac(0.1f);
			if (o->LifeTime < 15)
			{
				{
					const double timepowFactor = timepow(1.2f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
			}
		}
		else if (o->SubType == 8 || o->SubType == 9)
		{
			if (o->Target == NULL) { o->Live = false; break; }
			o->Live = o->Target->Live;
			VectorCopy(o->Target->Position, o->Position);
			if (o->SubType == 8) o->Position[2] = 300.f;
			else if (o->SubType == 9) o->Position[2] += timefac(o->MultiUse);
		}
		else if (o->SubType == 12 || o->SubType == 13 || o->SubType == 14 || o->SubType == 17 || o->SubType == 15 || o->SubType == 18)
		{
			if (o->Target != NULL)
			{
				if (o->Target->Live == false) o->Live = false;
				if (o->SubType == 17 && o->Live == true) Vector(1.0f, 1.0f, 0.2f, o->Light);
				if (o->SubType == 14 && o->Live == true)
				{
					CreateSprite(BITMAP_SPARK + 1, o->Position, 5.0f, o->Light, NULL);
					CreateParticleSync(BITMAP_SMOKE, o->Position, o->Angle, o->Light, 34, 1.0f);
					CreateParticleSync(BITMAP_SMOKE, o->Position, o->Angle, o->Light, 35, 1.0f);
					Vector(0.7f, 0.3f, 0.3f, o->Light);
					CreateParticleSync(BITMAP_SPARK + 1, o->Position, o->Angle, o->Light, 10, 4.0f);
					Vector(1.0f, 1.0f, 0.2f, o->Light);
				}
				else if (o->SubType == 15 && o->Live == true)
				{
					CreateParticleSync(BITMAP_SHINY, o->Position, o->Angle, o->Light, 3, 0.5f);
					CreateParticleSync(BITMAP_SHINY, o->Position, o->Angle, o->Light, 3, 0.5f);
				}
				if (o->LifeTime < 15)
				{
					{
						const double timepowFactor = timepow(1.2f);
						o->Light[0] /= timepowFactor;
						o->Light[1] /= timepowFactor;
						o->Light[2] /= timepowFactor;
					}
				}
				if (o->SubType != 18)
				{
					Luminosity = (float)(rand() % 4 + 8) * 0.03f;
					Vector(Luminosity * 0.4f, Luminosity, Luminosity * 0.8f, Light);
					AddTerrainLight(o->Position[0], o->Position[1], Light, 2, PrimaryTerrainLight);
				}
			}
			else o->Live = false;
		}
		else if (o->SubType == 19 || o->SubType == 20)
		{
			vec3_t pos, Angle;
			float Mat[3][4];
			VectorSubtract(o->Target->Position, o->Target->StartPosition, pos);
			VectorCopy(o->Target->StartPosition, o->TargetPosition);
			AngleMatrix(o->Angle, Mat);
			{
				const double timepowFactor = timepow(3.f);
				pos[0] /= timepowFactor;
				pos[1] /= timepowFactor;
				pos[2] /= timepowFactor;
			}
			for (int j = 0; j < 3; j++)
			{
				if (o->SubType == 19) Angle[1] += (30.f);
				VectorAdd(o->TargetPosition, pos, o->TargetPosition);
				vec3_t position;
				AngleMatrix(Angle, Matrix);
				VectorRotate(o->Direction, Matrix, position);
				VectorAdd(o->TargetPosition, position, o->Position);
				if (o->NumTails < (o->MaxTails - 1) || o->Skill != 0)
					CreateTail(o, Mat);
			}
		}
		else
		{
			vec3_t pos;
			float Mat[3][4];
			if (o->Target->Live)
			{
				vec3_t Angle;
				VectorSubtract(o->Target->Position, o->Target->StartPosition, pos);
				VectorCopy(o->Target->StartPosition, o->TargetPosition);
				VectorCopy(o->Target->HeadAngle, Angle);
				AngleMatrix(o->Angle, Mat);
				{
					const double timepowFactor = timepow(3.f);
					pos[0] /= timepowFactor;
					pos[1] /= timepowFactor;
					pos[2] /= timepowFactor;
				}
				Angle[1] += (o->Velocity - 90);
				for (int j = 0; j < 3; j++)
				{
					Angle[1] += (30.f);
					VectorAdd(o->TargetPosition, pos, o->TargetPosition);
					vec3_t position;
					AngleMatrix(Angle, Matrix);
					VectorRotate(o->Direction, Matrix, position);
					VectorAdd(o->TargetPosition, position, o->Position);
					if (o->NumTails < (o->MaxTails - 1) || o->Skill != 0)
						CreateTail(o, Mat);
				}
				if (o->LifeTime < 15)
				{
					{
						const double timepowFactor = timepow(1.5f);
						o->Light[0] /= timepowFactor;
						o->Light[1] /= timepowFactor;
						o->Light[2] /= timepowFactor;
					}
				}
			}
			else
			{
				o->LifeTime = -1;
				o->life_time_work = standlimit((int)o->LifeTime);
				VectorCopy(o->TargetPosition, o->Position);
				o->Position[2] += timefac(50.f);
			}
		}
		break;
	case BITMAP_DRAIN_LIFE_GHOST:
		if (o->SubType == 0)
		{
			OBJECT* pSourceObj = o->Target;
			OBJECT* pTargetObj = pSourceObj->Owner;
			vec3_t vTargetPos;
			VectorCopy(pTargetObj->Position, vTargetPos);
			vTargetPos[2] = o->TargetPosition[2];
			Distance = MoveHumming(o->Position, o->Angle, vTargetPos, o->Velocity);
			o->Velocity += timefac(2.f);
			if (o->LifeTime < 10)
			{
				{
					const double timepowFactor = timepow(1.2f);
					o->Light[0] /= timepowFactor;
					o->Light[1] /= timepowFactor;
					o->Light[2] /= timepowFactor;
				}
				VectorCopy(o->Light, Light);
			}
		}
		break;
	case BITMAP_PIN_LIGHT:
		o->Velocity += timefac(0.1f);
		VectorScale(o->Light, timepow(0.9f), o->Light);
		break;
	case BITMAP_FORCEPILLAR:
		if (!o->Target->Live || (o->Target->Type != MODEL_DOWN_ATTACK_DUMMY_L && o->Target->Type != MODEL_DOWN_ATTACK_DUMMY_R))
		{
			o->Live = false;
			return;
		}
		gmClientModels->GetModel(o->Target->Type)->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame,
			o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
		gmClientModels->GetModel(o->Target->Type)->TransformByObjectBone(o->Position, o->Target, 0);
		break;
	case BITMAP_SWORDEFF:
		if (!o->Target->Live)
		{
			o->Live = false;
			return;
		}
		gmClientModels->GetModel(o->Target->Type)->Animation(BoneTransform, o->Target->AnimationFrame, o->Target->PriorAnimationFrame,
			o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
		gmClientModels->GetModel(o->Target->Type)->TransformByObjectBone(o->Position, o->Target, 5);
		break;
	case BITMAP_GROUND_WIND:
		if (!o->Target->Live || (o->Target->Type != MODEL_DRAGON_KICK_DUMMY))
		{
			o->Live = false;
			return;
		}
		{
			BMD* pModel = gmClientModels->GetModel(o->Target->Type);
			if (pModel)
			{
				float TargetAniFrame = o->Target->AnimationFrame + (o->SubType * o->Target->AlphaTarget);
				pModel->Animation(BoneTransform, TargetAniFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
				pModel->TransformByObjectBone(o->Position, o->Target, 2);
				o->Position[2] += timefac(20.0f);
				VectorScale(o->Light, timepow(0.7f), o->Light);
			}
		}
		break;
	case BITMAP_LAVA:
		if (!o->Target->Live)
		{
			o->Live = false;
			return;
		}
		{
			BMD* pModel = gmClientModels->GetModel(o->Target->Type);
			if (pModel)
			{
				int TempFrame = o->SubType;
				if (o->SubType >= 7) TempFrame -= 7;
				float TargetAniFrame = o->Target->AnimationFrame - (((o->Velocity * 10.0f) - TempFrame) * 0.1f);
				pModel->Animation(BoneTransform, TargetAniFrame, o->Target->PriorAnimationFrame, o->Target->PriorAction, o->Target->Angle, o->Target->HeadAngle, false, false);
				if (o->SubType >= 7) pModel->TransformByObjectBone(o->Position, o->Target, 28);
				else pModel->TransformByObjectBone(o->Position, o->Target, 36);
				VectorScale(o->Light, 0.8f, o->Light);
			}
		}
		break;
	case BITMAP_SWORDEFFOR2_BLUR:
	{
		OBJECT* owner = o->Target;
		if (!owner || !owner->Live || owner->Type != MODEL_PHOENIX_SHOT_EFFECT)
		{
			o->Live = false;
			return;
		}
		BMD* pModel = gmClientModels->GetModel(owner->Type);
		if (pModel)
		{
			pModel->Animation(BoneTransform, owner->AnimationFrame, owner->PriorAnimationFrame, owner->PriorAction, owner->Angle, owner->HeadAngle, false, false);
			float Velocity = (double)(o->m_sTargetIndex - (float)o->LifeTime) * owner->Velocity * 0.04;
			pModel->PlayAnimation(&owner->AnimationFrame, &owner->PriorAnimationFrame, &owner->PriorAction, Velocity, owner->Position, owner->Angle);
			if (owner->AnimationFrame < 18.0 && owner->AnimationFrame >= 3.0 && checkNormalizer)
			{
				int iBoneNumber1[] = { 1, 5 };
				int iBoneNumber2[] = { 2, 6 };
				int v213 = (o->SubType != 1);
				Action_t* mtAction = gmClientModels->GetModelAction(owner->Type, owner->CurrentAction);
				if (mtAction)
				{
					float PlaySpeed = mtAction->PlaySpeed;
					Velocity = (owner->Velocity + 0.5);
					float AnimationFrame1 = (owner->AnimationFrame - PlaySpeed);
					float AnimationFrame2 = (owner->AnimationFrame - Velocity);
					vec3_t StartRelative, EndRelative;
					Vector(0.0, 0.0, 0.0, EndRelative);
					Vector(0.0, 0.0, 0.0, StartRelative);
					for (int i4 = 0; i4 < 10; ++i4)
					{
						pModel = gmClientModels->GetModel(owner->Type);
						if (!pModel) break;
						pModel->Animation(BoneTransform, AnimationFrame2, ((int)(AnimationFrame2)-1), owner->PriorAction, owner->Angle, owner->HeadAngle, true, true);
						pModel->TransformByObjectBone(o->Position, owner, iBoneNumber1[v213], 0);
						StartRelative[0] = o->Position[0]; StartRelative[1] = o->Position[1]; StartRelative[2] = o->Position[2];
						pModel->TransformByObjectBone(o->Position, owner, iBoneNumber2[v213], 0);
						EndRelative[0] = o->Position[0]; EndRelative[1] = o->Position[1]; EndRelative[2] = o->Position[2];
						CreateObjectBlur(owner, StartRelative, EndRelative, o->Light, o->TexType, 0, v213 + 1, -1);
						AnimationFrame1 += (PlaySpeed / 10.0);
						AnimationFrame2 += (Velocity / 10.0);
					}
				}
			}
		}
	}
	break;
	}

	if (o->m_bCreateTails)
	{
		if (o->Type == BITMAP_JOINT_ENERGY && o->SubType == 54)
			CreateTail(o, Matrix, true);
		else if (HasTimedRibbon(o))
		{
			// Only the tip is generated here. History follows the wearer in local space.
			o->NumTails = -1;
			CreateTail(o, Matrix);
			const float* anchor = o->Type == MODEL_SPEARSKILL ? o->TargetPosition : nullptr;
			o->NumTails = s_Ribbons[iIndex].Update(o->Tails, o->MaxTails, anchor, timefac(1.) / REFERENCE_FPS);
		}
		else
			CreateTail(o, Matrix);
	}

	o->LifeTime -= timefac(1.f);
	o->life_time_work--;

	if (o->LifeTime < 0)
	{
		o->Live = false;
	}
	else if (((o->Type == BITMAP_FLARE || o->Type == BITMAP_FLARE_BLUE) && (o->SubType == 4 || o->SubType == 12)))
	{
		if (o->life_time_work % standlimit(12))
			MoveJoint(o, iIndex);
	}
}

void MoveJoints()
{
    static const bool profile=GetPrivateProfileIntA("Renderer","Stats",0,".\\config.ini")!=0;
    JointUpdateProfile::Begin(GetTickCount(),profile);
    ParticleAllocationBurst::Scope particleBurst;
	for (int i = 0; i < g_JointActiveEnd; i++)
	{
		JOINT* o = &Joints[i];
		if (o->Live)
		{
            JointUpdateProfile::Scope updateProfile(o->Type,o->SubType);
			MoveJoint(o, i);
		}
	}

    JointUpdateProfile::End(GetTickCount(),World,g_JointActiveEnd);
	while (g_JointActiveEnd > 0 && !Joints[g_JointActiveEnd - 1].Live)
		--g_JointActiveEnd;
}

void RenderJoints(BYTE bRenderOneMore)
{
	if (g_pOption->GetRenderEffect() == false)
		return;
	static const bool batchSkillsDefault=GetPrivateProfileIntA("Renderer","BatchSkillJoints",0,".\\config.ini")!=0;
    static const bool batchTrial=GetPrivateProfileIntA("Renderer","JointBatchTrial",0,".\\config.ini")!=0;
    JointBatchTrial::Get().Begin(batchTrial,GetTickCount(),SceneFlag==MAIN_SCENE?World:-1,g_JointActiveEnd);
    const int batchMode=JointBatchTrial::Get().Mode();
    const bool batchSkills=batchMode>=0 ? batchMode!=0 : batchSkillsDefault;
    const auto batchStart=std::chrono::steady_clock::now();
    const int adaptiveStride = GetAdaptiveJointRenderStride(g_JointActiveEnd);
	GLint mobileClampSnapshot = -1;
    unsigned batchedJoints=0,batchedSegments=0,compatibleJoints=0;

	for (int i = 0; i < g_JointActiveEnd; i++)
	{
		JOINT* o = &Joints[i];
		if (adaptiveStride > 1 && o->Live && IsRemoteTargetJoint(o) &&
			!IsProtectedCombatJoint(o->Type, o->SubType) && (i % adaptiveStride) != 0)
		{
			continue;
		}

		if (o->Live && o->Type == BITMAP_JOINT_ENERGY && o->SubType == 54 &&
			o->Target != NULL && o->Target->CurrentAction != MONSTER01_ATTACK1)
			continue;

		if (o->Live && o->Type == MODEL_SPEARSKILL && o->SubType == 18)
		{
			if (bRenderOneMore != 2 && g_pOption->IsSkillEffectsEnabled() &&
				(SceneFlag != MAIN_SCENE || TestFrustrum(o->Position, 800.f) ||
				 TestFrustrum(o->TargetPosition, 400.f)))
				RenderDeathStabJoint(o);
			continue;
		}

		if (o->Live && o->NumTails > 0 && o->RenderFace != 0)
		{
			if (bRenderOneMore == 1 && o->byOnlyOneRender == 2)
				continue;
			else if (bRenderOneMore == 2 && o->byOnlyOneRender == 1)
				continue;

			if (SceneFlag == MAIN_SCENE && !TestFrustrum(o->Position, 800.0f))
				continue;

			switch (o->RenderType)
			{
			case RENDER_TYPE_ALPHA_BLEND: EnableAlphaBlend(); break;
			case RENDER_TYPE_ALPHA_TEST: EnableAlphaTest(); break;
			case RENDER_TYPE_ALPHA_BLEND_MINUS: EnableAlphaBlendMinus(); break;
			case RENDER_TYPE_ALPHA_BLEND_OTHER: EnableAlphaBlend2(); break;
			}

			MobileSpiritRenderScope mobileRender(
				o->Type == BITMAP_JOINT_SPIRIT && o->SubType == MOBILE_EVIL_SPIRIT_SUBTYPE, &mobileClampSnapshot);

			if (o->Type == BITMAP_JOINT_HEALING && o->SubType == 8)
				DisableDepthTest();

			if (o->Type == MODEL_SPEARSKILL)
			{
				float fAlpha;
				switch (o->SubType)
				{
				case 0:
				case 1:
				case 2:
				case 4:
				case 9:
				case 10:
					fAlpha = (float)min((float)o->LifeTime, 20) * 0.05f;
					glColor3f(fAlpha * o->Light[0], fAlpha * o->Light[1], fAlpha * o->Light[2]);
					break;
				case 3:
				case 5:
				case 6:
				case 7:
				case 8:
				case 16:
				case 14:
				case 17:
					glColor3f(o->Light[0], o->Light[1], o->Light[2]);
					break;
				case 15:
					glColor3f(o->Light[0], o->Light[1], o->Light[2]);
					EnableAlphaBlendMinus();
					break;
				}
			}
			else if (o->Type == BITMAP_FLARE_BLUE && o->SubType == 20)
			{
				EnableAlphaBlend2();
				glColor3fv(o->Light);
			}
			else if (o->Type == BITMAP_SMOKE && o->SubType == 0)
			{
				float fAlpha = (float)min((int)o->LifeTime, 20) * 0.1f;
				glColor3f(fAlpha * o->Light[0], fAlpha * o->Light[1], fAlpha * o->Light[2]);
			}
			else if (o->Type == BITMAP_JOINT_SPARK)
			{
				if (o->SubType == 5) BindTexture(o->TexType);
			}
			else
			{
				glColor3fv(o->Light);
			}

			BindTexture(o->TexType);

			// Chaotic Diseier: identical quads in the same order, one submission per
			// trail instead of color readback and array setup for every segment.
			if (o->Type == BITMAP_2LINE_GHOST && o->SubType == 0 &&
				!o->bTileMapping && o->m_byReverseUV == 0 && o->MaxTails > 1)
			{
				glBegin(GL_QUADS);
				for (int j = 0; j < o->NumTails; ++j)
				{
					const float L1 = (o->NumTails - j) / (float)(o->MaxTails - 1);
					const float L2 = (o->NumTails - (j + 1)) / (float)(o->MaxTails - 1);
					if ((o->RenderFace & RENDER_FACE_ONE) == RENDER_FACE_ONE)
					{
						glTexCoord2f(L1, 1.f); glVertex3fv(o->Tails[j][2]);
						glTexCoord2f(L1, 0.f); glVertex3fv(o->Tails[j][3]);
						glTexCoord2f(L2, 0.f); glVertex3fv(o->Tails[j + 1][3]);
						glTexCoord2f(L2, 1.f); glVertex3fv(o->Tails[j + 1][2]);
					}
					if ((o->RenderFace & RENDER_FACE_TWO) == RENDER_FACE_TWO)
					{
						glTexCoord2f(L1, 0.f); glVertex3fv(o->Tails[j][0]);
						glTexCoord2f(L1, 1.f); glVertex3fv(o->Tails[j][1]);
						glTexCoord2f(L2, 1.f); glVertex3fv(o->Tails[j + 1][1]);
						glTexCoord2f(L2, 0.f); glVertex3fv(o->Tails[j + 1][0]);
					}
				}
				glEnd();
				continue;
			}

            const bool compatibleTail=o->NumTails>1 &&
                (o->Type==BITMAP_JOINT_THUNDER || o->Type==BITMAP_JOINT_THUNDER+1 ||
                 o->Type==BITMAP_JOINT_ENERGY || o->Type==BITMAP_JOINT_SPIRIT ||
                 o->Type==BITMAP_JOINT_SPARK || o->Type==BITMAP_JOINT_FORCE);
            if(compatibleTail)++compatibleJoints;
            const bool batchTail=batchSkills && compatibleTail;
            if(batchTail){glBegin(GL_QUADS);++batchedJoints;batchedSegments+=o->NumTails;}
			for (int j = 0; j < o->NumTails; j++)
			{
				if (o->Type == BITMAP_SMOKE && o->SubType == 0 && j < 1)
					continue;
				else if (o->Type == BITMAP_JOINT_HEALING && (o->SubType == 9 || o->SubType == 10) && j == o->NumTails - 1)
					continue;

				float Light1, Light2;
				if (o->bTileMapping)
				{
					Light1 = (o->NumTails - (j)) / 16.f;
					Light2 = (o->NumTails - (j + 1)) / 16.f;
				}
				else if (o->m_byReverseUV == 3)
				{
					Light1 = 1.f - (j) / (float)(o->MaxTails - 1);
					Light2 = 1.f - (j + 1) / (float)(o->MaxTails - 1);
				}
				else
				{
					Light1 = (o->NumTails - (j)) / (float)(o->MaxTails - 1);
					Light2 = (o->NumTails - (j + 1)) / (float)(o->MaxTails - 1);
				}

				float Scroll = (float)((int)WorldTime % 1000) * 0.001f;

				if (o->Type == BITMAP_JOINT_THUNDER || o->Type == BITMAP_JOINT_THUNDER + 1)
				{
					// Gigantic Storm usa subtipo 0; evita superexposicao das caudas.
					// Reduz somente o brilho das caudas da Gigantic Storm; densidade,
					// alcance e quantidade de segmentos permanecem inalterados.
					const float intensidade = (o->SubType == 0) ? 0.68f : 2.0f;
					Light1 *= intensidade; Light2 *= intensidade;
					Light1 -= Scroll; Light2 -= Scroll;
				}
				if (o->Type == BITMAP_FLARE_FORCE && o->SubType >= 0 && o->SubType <= 4 || (o->SubType >= 11 && o->SubType <= 13))
				{
					Light1 = (o->NumTails - (j)) / (float)((o->MaxTails - 1) / 2);
					Light2 = (o->NumTails - (j + 1)) / (float)((o->MaxTails - 1) / 2);
					Light1 -= Scroll; Light2 -= Scroll;
				}
				if (o->bTileMapping)
				{
					Scroll *= 2.f; Light1 *= 2.f; Light2 *= 2.f;
					Light1 -= Scroll; Light2 -= Scroll;
				}

				if (o->Type == BITMAP_JOINT_FORCE && o->SubType == 0)
				{
					float Luminosity = ((float)((o->MaxTails - j) / (float)(o->MaxTails)) * 2);
					Luminosity *= (o->Light[0]);
					glColor3f(Luminosity, Luminosity, Luminosity);

					if(!batchTail)glBegin(GL_QUADS);
					glTexCoord2f(Light1, 0.f); glVertex3fv(o->Tails[j][0]);
					glTexCoord2f(Light1, 1.f); glVertex3fv(o->Tails[j][1]);
					glTexCoord2f(Light2, 1.f); glVertex3fv(o->Tails[j + 1][1]);
					glTexCoord2f(Light2, 0.f); glVertex3fv(o->Tails[j + 1][0]);
					if(!batchTail)glEnd();
				}
				else
				{
					if (o->Type == MODEL_SPEARSKILL && (o->SubType == 0 || o->SubType == 4 || o->SubType == 9))
					{
						vec3_t Light;
						float scale = 0.7f;
						if (o->Target != NULL)
						{
							float fJointHeight;
							if (o->SubType == 9) fJointHeight = (o->Tails[j][0][2] - (o->Target->Position[2] + 180)) * 0.01f;
							else fJointHeight = (o->Tails[j][0][2] - (o->Target->Position[2] + 50)) * 0.01f;

							if (fJointHeight > 0)
							{
								Vector(o->Light[0] - fJointHeight, o->Light[1] - fJointHeight, o->Light[2] - fJointHeight, Light);
								glColor3fv(Light);
							}
							else
							{
								VectorCopy(o->Light, Light);
								glColor3fv(o->Light);
							}
						}
						else glColor3f(1.f, 1.f, 1.f);

						if (j == (o->NumTails / 2))
						{
							vec3_t Position;
							Vector(0.f, 0.f, 0.f, Position);
							for (int k = 0; k < 4; ++k)
								VectorAdd(o->Tails[j][k], Position, Position);
							VectorScale(Position, 0.25f, Position);
							CreateSprite(BITMAP_FLARE_BLUE, Position, scale, Light, NULL);
						}
					}
					else if (o->Type == BITMAP_JOINT_HEALING && (o->SubType == 9 || o->SubType == 10))
					{
						if (o->Target != NULL)
						{
							vec3_t Light;
							float scale = 0.7f;
							float fJointHeight = (j) * 0.01f;
							o->Light[0] *= 0.9978f; o->Light[1] *= 0.9978f; o->Light[2] *= 0.9978f;
							Vector(o->Light[0] - fJointHeight, o->Light[1] - fJointHeight, o->Light[2] - fJointHeight, Light);
							glColor3fv(Light);
							vec3_t Position;
							Vector(0.f, 0.f, 0.f, Position);
							for (int k = 0; k < 4; ++k)
								VectorAdd(o->Tails[j][k], Position, Position);
							VectorScale(Position, 0.25f, Position);
							if (o->SubType == 9) scale = 0.5f;
							CreateSprite(BITMAP_FLARE_BLUE, Position, scale, Light, NULL);
						}
					}
					else if (o->Type == BITMAP_JOINT_THUNDER + 1 && o->SubType == 0)
					{
						int tail = (int)(o->Light[2]);
						if (tail == j)
						{
							float l = o->Light[2] - j;
							glColor3f(l, l, l);
						}
						else if (tail < j) glColor3f(0.f, 0.f, 0.f);
						else glColor3f(0.7f, 0.7f, 0.7f);
					}
					else if (o->Type == BITMAP_FLARE + 1 && o->SubType == 6)
					{
						if (j == 0)
						{
							vec3_t Position;
							Vector(0.f, 0.f, 0.f, Position);
							for (int k = 0; k < 4; ++k)
								VectorAdd(o->Tails[j][k], Position, Position);
							VectorScale(Position, 0.25f, Position);
							CreateSprite(BITMAP_FLARE_BLUE, Position, 0.5f, o->Light, NULL, (float)(rand() % 360), 3);
							CreateSprite(BITMAP_SHINY + 1, Position, 1.5f, o->Light, NULL, (float)(rand() % 360), 3);
						}
					}
					else if (o->Type == BITMAP_FLARE + 1 && o->SubType == 8)
					{
						if (j == 0)
						{
							vec3_t Position;
							Vector(0.f, 0.f, 0.f, Position);
							for (int k = 0; k < 4; ++k)
								VectorAdd(o->Tails[j][k], Position, Position);
							VectorScale(Position, 0.25f, Position);
							CreateSprite(BITMAP_FLARE_BLUE, Position, 0.3f, o->Light, NULL, (float)(rand() % 360), 3);
							CreateSprite(BITMAP_SHINY + 1, Position, 1.f, o->Light, NULL, (float)(rand() % 360), 3);
						}
					}
					else if (o->Type == BITMAP_FLARE_FORCE && (o->SubType >= 0 && o->SubType <= 4) || (o->SubType >= 11 && o->SubType <= 13))
					{
						float Luminosity = ((float)((o->NumTails - 1 - j) / (float)(o->MaxTails)) * 2);
						glColor3f(o->Light[0] * Luminosity, o->Light[1] * Luminosity, o->Light[2] * Luminosity);
					}
					else if (o->Type == BITMAP_JOINT_FORCE && o->SubType == 1)
					{
						float Luminosity = (1.f - (o->NumTails - j) / (float)(o->NumTails)) * 2.f;
						glColor3f(o->Light[0] * Luminosity, o->Light[1] * Luminosity, o->Light[2] * Luminosity);
					}


					if (o->Type == BITMAP_FLARE && o->SubType == 22)
					{
						vec3_t t_bias;
						VectorSubtract(o->Target->Position, o->StartPosition, t_bias);
						glMatrixMode(GL_MODELVIEW);
						glPushMatrix();
						glTranslatef(t_bias[0], t_bias[1], t_bias[2]);
						if(!batchTail)glBegin(GL_QUADS);
						glTexCoord2f(Light1, 1.f); glVertex3fv(o->Tails[j][2]);
						glTexCoord2f(Light1, 0.f); glVertex3fv(o->Tails[j][3]);
						glTexCoord2f(Light2, 0.f); glVertex3fv(o->Tails[j + 1][3]);
						glTexCoord2f(Light2, 1.f); glVertex3fv(o->Tails[j + 1][2]);
						glTexCoord2f(Light1, 0.f); glVertex3fv(o->Tails[j][0]);
						glTexCoord2f(Light1, 1.f); glVertex3fv(o->Tails[j][1]);
						glTexCoord2f(Light2, 1.f); glVertex3fv(o->Tails[j + 1][1]);
						glTexCoord2f(Light2, 0.f); glVertex3fv(o->Tails[j + 1][0]);
						if(!batchTail)glEnd();
						glPopMatrix();
						continue;
					}

					float V1 = 0.f, V2 = 1.f;
					float L1 = Light1, L2 = Light2;
					if (o->m_byReverseUV == 1) { V1 = 1.f; V2 = 0.f; }
					else if (o->m_byReverseUV == 2) { L1 = 1.f - L1; L2 = 1.f - L2; }

					// Both faces share the current color and texture. Submit directly
					// without driver color readback, temporary arrays, or per-face state toggles.
					if(!batchTail)glBegin(GL_QUADS);
					if ((o->RenderFace & RENDER_FACE_ONE) == RENDER_FACE_ONE)
					{
						glTexCoord2f(L1, V2); glVertex3fv(o->Tails[j][2]);
						glTexCoord2f(L1, V1); glVertex3fv(o->Tails[j][3]);
						glTexCoord2f(L2, V1); glVertex3fv(o->Tails[j + 1][3]);
						glTexCoord2f(L2, V2); glVertex3fv(o->Tails[j + 1][2]);
					}
					if ((o->RenderFace & RENDER_FACE_TWO) == RENDER_FACE_TWO)
					{
						if (o->Type == BITMAP_JOINT_THUNDER || o->Type == BITMAP_JOINT_THUNDER + 1)
						{
							L1 += (Scroll * 2.f);
							L2 += (Scroll * 2.f);
						}
						glTexCoord2f(L1, V1); glVertex3fv(o->Tails[j][0]);
						glTexCoord2f(L1, V2); glVertex3fv(o->Tails[j][1]);
						glTexCoord2f(L2, V2); glVertex3fv(o->Tails[j + 1][1]);
						glTexCoord2f(L2, V1); glVertex3fv(o->Tails[j + 1][0]);
					}
					if(!batchTail)glEnd();
				}
			}
			if(batchTail)glEnd();
            if (o->Type == BITMAP_JOINT_HEALING && o->SubType == 8)
				EnableDepthTest();
			if (o->Type == BITMAP_JOINT_THUNDER + 1 && o->SubType == 6)
			{
				vec3_t Light;
				EnableAlphaBlend();
				o->Velocity /= (timepow(1.1f));
				Vector(o->Velocity, o->Velocity, o->Velocity, Light);
				RenderTerrainAlphaBitmap(BITMAP_MAGIC + 1, o->TargetPosition[0], o->TargetPosition[1], 2.f, 2.f, Light);
				DisableAlphaBlend();
			}
		}
	}
    JointBatchTrial::Get().End(GetTickCount(),std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-batchStart).count(),RealRenderFPS);
    static DWORD lastBatchLog=0;const DWORD batchNow=GetTickCount();
    static const bool jointStatsEnabled = GetPrivateProfileIntA("Renderer", "Stats", 0, ".\\config.ini") != 0;
    if(jointStatsEnabled && batchNow-lastBatchLog>=5000){lastBatchLog=batchNow;
        FILE* log=fopen("JointBatchProfile.log","a");if(log){
            fprintf(log,"Time=%lu Pass=%u ActiveEnd=%d BatchedJoints=%u BatchedSegments=%u CompatibleJoints=%u Mode=%d\n",batchNow,(unsigned)bRenderOneMore,g_JointActiveEnd,batchedJoints,batchedSegments,compatibleJoints,batchMode);fclose(log);
        }
    }
}

void GetMagicScrew(int iParam, vec3_t vResult, float fSpeedRate)
{
	double iFrame = gsteady_clock->GetDeltAccumulated() + iParam;
	vec3_t vDirTemp;
	float fSpeed[3] = { 0.048f, 0.0613f, 0.1113f };
	fSpeed[0] *= (fSpeedRate);
	fSpeed[1] *= (fSpeedRate);
	fSpeed[2] *= (fSpeedRate);

	const float angle = (float)(iFrame + 55555) * fSpeed[0];
	const float sinAngle = sinf(angle);
	const float phase = (float)iFrame * fSpeed[1];
	vDirTemp[0] = sinAngle * cosf(phase);
	vDirTemp[1] = sinAngle * sinf(phase);
	vDirTemp[2] = cosf(angle);

	float fSinAdd = sinf((float)(iFrame + 11111) * fSpeed[2]);
	float fCosAdd = cosf((float)(iFrame + 11111) * fSpeed[2]);

	vResult[2] = vDirTemp[0];
	vResult[1] = fSinAdd * vDirTemp[1] + fCosAdd * vDirTemp[2];
	vResult[0] = fCosAdd * vDirTemp[1] - fSinAdd * vDirTemp[2];
}
