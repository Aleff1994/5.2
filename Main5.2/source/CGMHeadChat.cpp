#include "stdafx.h"
#include "ClientFrameRate.h"
#include "ThinTextOutline.h"
#include "jpexs.h"
#include "UIControls.h"
#include "MapManager.h"
#include "NewUISystem.h"
#include "ZzzInterface.h"
#include "MultiLanguage.h"
#include "UIGuildInfo.h"
#include "GMBattleCastle.h"
#include "PersonalShopTitleImp.h"
#include "CGMHeadChat.h"
#include "CGMProtect.h"
#include "ZzzLodTerrain.h"
static bool g_CrowdHeadChatLodEnabled = false;

static DWORD GetMonsterDifficultyNameColor(CHARACTER* pCharacter)
{
	if (!pCharacter || !Hero)
	{
		return ARGB(255, 255, 255, 255);
	}

	const int levelDifference = pCharacter->MonsterLevel - Hero->Level;

	if (levelDifference <= -50) return ARGB(255, 165, 175, 185); // muito fraco
	if (levelDifference <= -15) return ARGB(255, 100, 235, 120); // fraco
	if (levelDifference <= 15)  return ARGB(255, 255, 225, 70);  // equilibrado
	if (levelDifference <= 50)  return ARGB(255, 255, 145, 45);  // forte
	return ARGB(255, 255, 65, 85);                              // muito forte
}

static bool IsCrowdHeadChatFar(CHARACTER* pCharacter)
{
	if (!pCharacter || !Hero || pCharacter == Hero)
	{
		return false;
	}

	OBJECT* o = &pCharacter->Object;
	if (!o->Live || !o->Visible)
	{
		return false;
	}

	const float dx = o->Position[0] - Hero->Object.Position[0];
	const float dy = o->Position[1] - Hero->Object.Position[1];
	const float distanceLimit = TERRAIN_SCALE * 4.0f;

	return ((dx * dx) + (dy * dy)) > (distanceLimit * distanceLimit);
}

static bool IsMouseOverCharacterBody(CHARACTER* pCharacter)
{
	if (pCharacter == NULL || !pCharacter->Object.Live || !pCharacter->Object.Visible)
		return false;

	OBJECT* object = &pCharacter->Object;
	if (pCharacter == Hero)
	{
		return CollisionDetectLineToOBB(MousePosition, MouseTarget, object->OBB);
	}
	vec3_t headPosition;
	vec3_t footPosition;
	int headX = 0, headY = 0;
	int footX = 0, footY = 0;

	Vector(object->Position[0], object->Position[1],
		object->Position[2] + object->BoundingBoxMax[2] + 100.f,
		headPosition);
	Projection(headPosition, &headX, &headY);

	Vector(object->Position[0], object->Position[1],
		RequestTerrainHeight(object->Position[0], object->Position[1]) + 5.f,
		footPosition);
	Projection(footPosition, &footX, &footY);

	const int hoverTop = headY - 18;
	const int hoverBottom = max(headY + 36, footY + 12);
	const int hoverCenterX = (headX + footX) / 2;
	return MouseX >= (hoverCenterX - 35.0f) / g_fScreenRate_x &&
		MouseX < (hoverCenterX + 35.0f) / g_fScreenRate_x &&
		MouseY >= hoverTop / g_fScreenRate_y && MouseY < hoverBottom / g_fScreenRate_y;
}

int GetHoveredPlayerHeadIndex();

static int GetHoveredChatCharacterIndex()
{
	// Prioriza a selecao OBB calculada pelo proprio motor. Isso mantem nome,
	// guild e HP no mesmo alvo que o cursor realmente selecionou.
	if (SelectedCharacter >= 0 && SelectedCharacter < MAX_CHARACTERS_CLIENT)
	{
		CHARACTER* selected = gmCharacters->GetCharacter(SelectedCharacter);
		if (selected != NULL && selected->Object.Live && selected->Object.Visible &&
			(selected->GetKind() == KIND_PLAYER || selected->GetKind() == KIND_MONSTER))
			return SelectedCharacter;
	}

	static float cachedWorldTime = -1.f;
	static int cachedIndex = -1;
	if (cachedWorldTime == WorldTime)
		return cachedIndex;

	cachedWorldTime = WorldTime;
	cachedIndex = -1;
	int heroCandidate = -1;
	float bestDistance = 1000000.f;
	for (int index = 0; index < MAX_CHARACTERS_CLIENT; ++index)
	{
		CHARACTER* candidate = gmCharacters->GetCharacter(index);
		if (candidate == NULL ||
			(candidate->GetKind() != KIND_PLAYER && candidate->GetKind() != KIND_MONSTER) ||
			!IsMouseOverCharacterBody(candidate))
			continue;

		if (candidate == Hero)
		{
			heroCandidate = index;
			continue;
		}

		vec3_t position;
		int screenX = 0, screenY = 0;
		Vector(candidate->Object.Position[0], candidate->Object.Position[1],
			candidate->Object.Position[2] + candidate->Object.BoundingBoxMax[2] * 0.5f,
			position);
		Projection(position, &screenX, &screenY);
		const float dx = MouseX - ((float)screenX / g_fScreenRate_x);
		const float dy = MouseY - ((float)screenY / g_fScreenRate_y);
		const float distance = dx * dx + dy * dy;
		if (distance < bestDistance)
		{
			bestDistance = distance;
			cachedIndex = index;
		}
	}

	if (cachedIndex < 0)
		cachedIndex = heroCandidate;
	return cachedIndex;
}


#include "CGMFontLayer.h"

CGMHeadChat::CGMHeadChat() :Chat(MAX_CHAT)
{
}

CGMHeadChat::~CGMHeadChat()
{
}

CGMHeadChat* CGMHeadChat::Instance()
{
	static CGMHeadChat s_Instance;
	return &s_Instance;
}

HFONT GetClassicPlayerNameFont();

namespace
{
	struct GuildOffice
	{
		int status;
		const char* title;
		BYTE rgb[3];
		int height;
		const char* rows[12];
	};

	const GuildOffice* ReadGuildOffice(int status)
	{
		static const GuildOffice offices[] = {
		{ G_MASTER, "Guild Master", { 255, 218, 89 }, 11, {
			"000000010000000",
			"000000121000000",
			"010000010000010",
			"121000121000121",
			"011101111101110",
			"011111111111110",
			"001111111111100",
			"001222212222100",
			"001111111111100",
			"001000000000100",
			"001111111111100" } },
		{ G_SUB_MASTER, "Assistant Guild Master", { 111, 236, 255 }, 10, {
			"010000010000010",
			"011000111000110",
			"011110010011110",
			"001111101111100",
			"000112111211000",
			"011001111100110",
			"001110111011100",
			"000111010111000",
			"000001111100000",
			"000000010000000" } },
		{ G_BATTLE_MASTER, "Battle Master", { 255, 160, 86 }, 12, {
			"111000000000111",
			"121100000001121",
			"011110000011110",
			"001111000111100",
			"000111101111000",
			"000011111110000",
			"000001111100000",
			"000011111110000",
			"001111101111100",
			"010110101011010",
			"001100000001100",
			"011000000000110" } }
		};
		for (const GuildOffice& office : offices)
			if (office.status == status) return &office;
		return nullptr;
	}

	bool ClassicGuildPlayer(CHARACTER* owner)
	{
		return gmProtect->LookAndFeel == 2 && owner && owner->GetKind() == KIND_PLAYER;
	}

	bool HasGuildIdentity(CHARACTER* owner)
	{
		if (!ClassicGuildPlayer(owner) || owner->GuildStatus == G_NONE) return false;
		const int mark = owner->GuildMarkIndex;
		return mark >= 0 && mark < MAX_MARKS && mark != MARK_EDIT &&
			GuildMark[mark].Key != -1 && GuildMark[mark].GuildName[0];
	}

	// Keep only labels actually drawn on the last pass. The server can reuse slots.
	struct PlayerLabelHit
	{
		int slot, key;
		int left, top, right, bottom;
	};

	PlayerLabelHit playerLabels[MAX_CHAT * 2];
	int labelCount = 0;
	DWORD lastLabels = 0;
	int labelMap = -1;
	const GuildOffice* hoveredOffice = nullptr;
	int tipX = 0, tipY = 0;

	void RecordPlayerLabel(CHARACTER* player, int slot, int x, int y, int line, const char* text, bool badge)
	{
		if (slot < 0 || slot >= MAX_CHARACTERS_CLIENT || labelCount >= MAX_CHAT * 2 || !text || !*text) return;
		SIZE extent = {};
		g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), text, lstrlen(text), &extent);
		const int half = (extent.cx + 1) / 2;
		playerLabels[labelCount++] = { slot, player->Key, x - half - 2, y - 1,
			x + half + (badge ? 22 : 2), y + line + 1 };
	}

	void DrawOfficeSymbol(const GuildOffice& office, int x, int y)
	{
		// One batch, aligned to physical pixels; independent of the guild mark texture.
		glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_LIGHTING);
		glDisable(GL_CULL_FACE);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_ALPHA_TEST);
		glBegin(GL_QUADS);
		const auto block = [&](int left, int row, int w, int h) {
			const int top = (int)WindowHeight - y - row;
			glVertex2i(x + left, top);
			glVertex2i(x + left, top - h);
			glVertex2i(x + left + w, top - h);
			glVertex2i(x + left + w, top);
		};
		for (int pass = 0; pass < 2; ++pass)
		{
			for (int row = 0; row < office.height; ++row)
			{
				const char* pixels = office.rows[row];
				for (int col = 0; col < 15; )
				{
					const char value = pixels[col];
					int end = col + 1;
					while (end < 15 && pixels[end] == value) ++end;
					if (value != '0')
					{
						if (!pass)
						{
							glColor4ub(8, 6, 4, 255);
							block(col - 1, row - 1, end - col + 2, 3);
						}
						else
						{
							if (value == '2') glColor4ub(255, 253, 232, 255);
							else glColor3ubv(office.rgb);
							block(col, row, end - col, 1);
						}
					}
					col = end;
				}
			}
		}
		glEnd();
		glPopAttrib();
	}

	void DrawGuildOffice(CHARACTER* player, int centerX, int y, int lineHeight, const char* text)
	{
		if (!HasGuildIdentity(player)) return;
		const GuildOffice* office = ReadGuildOffice(player->GuildStatus);
		if (!office) return;
		SIZE extent = {};
		g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), text, lstrlen(text), &extent);
		const int x = centerX + (extent.cx + 1) / 2 + 5;
		const int top = y + (lineHeight - office->height) / 2;
		DrawOfficeSymbol(*office, x, top);
		const float mx = MouseX * g_fScreenRate_x, my = MouseY * g_fScreenRate_y;
		if (!MouseOnWindow && mx >= x - 2 && mx < x + 17 && my >= top - 2 && my < top + office->height + 2)
		{
			hoveredOffice = office;
			tipX = x + 7;
			tipY = y;
		}
	}

	void DrawOfficeTooltip()
	{
		if (!hoveredOffice) return;
		const HFONT savedFont = g_pRenderText->GetFont();
		const DWORD fg = g_pRenderText->GetTextColor(), bg = g_pRenderText->GetBgColor();
		const char* text = hoveredOffice->title;
		g_pRenderText->SetFont(GetClassicPlayerNameFont());
		SIZE extent = {};
		g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), text, lstrlen(text), &extent);
		const int width = (std::min)((int)WindowWidth, (int)extent.cx + 14);
		const int h = extent.cy + 6;
		const int x = (std::max)(2, (std::min)(tipX - width / 2, (int)WindowWidth - width - 2));
		const int y = tipY > h + 5 ? tipY - h - 5 : tipY + 20;
		g_pRenderText->SetBgColor(10, 10, 14, 238);
		g_pRenderText->SetTextColor(hoveredOffice->rgb[0], hoveredOffice->rgb[1], hoveredOffice->rgb[2], 255);
		g_pRenderText->RenderTextClipped(x, y, text, width, h, RT3_WRITE_CENTER);
		g_pRenderText->SetTextColor(fg);
		g_pRenderText->SetBgColor(bg);
		g_pRenderText->SetFont(savedFont);
	}
}

// Called by the world picker before the next set of labels is drawn.
int HoveredPlayerLabel()
{
	if (gmProtect->LookAndFeel != 2 || MouseOnWindow || labelMap != World ||
		GetTickCount() - lastLabels > 200 || g_fScreenRate_x <= 0.f || g_fScreenRate_y <= 0.f) return -1;
	const float x = MouseX * g_fScreenRate_x, y = MouseY * g_fScreenRate_y;
	for (int i = labelCount - 1; i >= 0; --i)
	{
		const PlayerLabelHit& hit = playerLabels[i];
		if (x < hit.left || x >= hit.right || y < hit.top || y >= hit.bottom) continue;
		CHARACTER* player = gmCharacters->GetCharacter(hit.slot);
		if (player && player->Key == hit.key && player->GetKind() == KIND_PLAYER &&
			player->Object.Live && player->Object.Visible && player->Object.Alpha > 0.f && player->Dead == 0)
			return hit.slot;
	}
	return -1;
}


void CGMHeadChat::AddGuildName(CHAT* c, CHARACTER* Owner)
{
	if (IsShopInViewport(Owner))
	{
		std::string summary;
		GetShopTitleSummary(Owner, summary);
		strcpy(c->szShopTitle, summary.c_str());
	}
	else
	{
		c->szShopTitle[0] = '\0';
	}

	CHARACTER* pCharacter = Owner;

	if (gmProtect->m_RenderCharacterName && pCharacter->GetKind() == KIND_PLAYER)
	{
		if (pCharacter->GuildMarkIndex >= 0 && GuildMark[pCharacter->GuildMarkIndex].UnionName[0])
		{
			wsprintf(c->Union, "%s>", GuildMark[pCharacter->GuildMarkIndex].UnionName);
		}
		else
		{
			c->Union[0] = NULL;
		}

		if (pCharacter->GuildMarkIndex >= 0)
		{
			c->GuildColor = 0;

			if (ClassicGuildPlayer(Owner))
			{
				if (HasGuildIdentity(Owner))
					sprintf_s(c->Guild, sizeof(c->Guild), "[%s]", GuildMark[Owner->GuildMarkIndex].GuildName);
				else
					c->Guild[0] = 0;
			}
			else if (c->Union[0] != NULL)
				wsprintf(c->Guild, "<%s - %s", GuildMark[Owner->GuildMarkIndex].GuildName, c->Union);
			else
				wsprintf(c->Guild, "<%s>", GuildMark[Owner->GuildMarkIndex].GuildName);
		}
		else
		{
			c->GuildColor = 0;
			c->Guild[0] = NULL;
		}
	}
	else
	{
		if (Owner->GuildMarkIndex >= 0 && GuildMark[Owner->GuildMarkIndex].UnionName[0])
		{
			if (Owner->GuildRelationShip == GR_UNION)
				wsprintf(c->Union, "<%s> %s", GuildMark[Owner->GuildMarkIndex].UnionName, GlobalText[1295]);
			if (Owner->GuildRelationShip == GR_UNIONMASTER)
			{
				if (Owner->GuildStatus == G_MASTER)
					wsprintf(c->Union, "<%s> %s", GuildMark[Owner->GuildMarkIndex].UnionName, GlobalText[1296]);
				else
					wsprintf(c->Union, "<%s> %s", GuildMark[Owner->GuildMarkIndex].UnionName, GlobalText[1295]);
			}
			else if (Owner->GuildRelationShip == GR_RIVAL)
			{
				if (Owner->GuildStatus == G_MASTER)
					wsprintf(c->Union, "<%s> %s", GuildMark[Owner->GuildMarkIndex].UnionName, GlobalText[1298]);
				else
					wsprintf(c->Union, "<%s> %s", GuildMark[Owner->GuildMarkIndex].UnionName, GlobalText[1297]);
			}
			else if (Owner->GuildRelationShip == GR_RIVALUNION)
				wsprintf(c->Union, "<%s> %s", GuildMark[Owner->GuildMarkIndex].UnionName, GlobalText[1299]);
			else
				wsprintf(c->Union, "<%s>", GuildMark[Owner->GuildMarkIndex].UnionName);
		}
		else
		{
			c->Union[0] = NULL;
		}

		if (Owner->GuildMarkIndex >= 0)
		{
			c->GuildColor = Owner->GuildTeam;

			if (ClassicGuildPlayer(Owner))
			{
				if (HasGuildIdentity(Owner))
					sprintf_s(c->Guild, sizeof(c->Guild), "[%s]", GuildMark[Owner->GuildMarkIndex].GuildName);
				else
					c->Guild[0] = 0;
			}
			else if (Owner->GuildStatus == G_PERSON && gmProtect->LookAndFeel != 2)
				wsprintf(c->Guild, "[%s] %s", GuildMark[Owner->GuildMarkIndex].GuildName, GlobalText[1330]);
			else if (Owner->GuildStatus == G_MASTER)
				wsprintf(c->Guild, "[%s] %s", GuildMark[Owner->GuildMarkIndex].GuildName, GlobalText[1300]);
			else if (Owner->GuildStatus == G_SUB_MASTER)
				wsprintf(c->Guild, "[%s] %s", GuildMark[Owner->GuildMarkIndex].GuildName, GlobalText[1301]);
			else if (Owner->GuildStatus == G_BATTLE_MASTER)
				wsprintf(c->Guild, "[%s] %s", GuildMark[Owner->GuildMarkIndex].GuildName, GlobalText[1302]);
			else
				wsprintf(c->Guild, "[%s]", GuildMark[Owner->GuildMarkIndex].GuildName);
		}
		else
		{
			c->GuildColor = 0;
			c->Guild[0] = NULL;
		}
	}
}

void CGMHeadChat::AddChat(CHAT* c, const char* Text, int Flag)
{
	int Time = 0;
	int Length = (int)strlen(Text);
	switch (Flag)
	{
	case 0:
		Time = Length * 2 + 160;
		break;
	case 1:
		Time = 1000;
		g_pChatListBox->AddText(c->ID, Text, SEASON3B::TYPE_CHAT_MESSAGE);
		break;
	}

#ifdef PLAYER_INFO_SYSTEM
	std::string ChatText;

	if (Length >= (20 * g_pMultiLanguage->GetNumByteForOneCharUTF8()))
	{
		CutText(Text, c->Text[0], c->Text[1], Length);
		c->LifeTime[0] = Time;
		c->LifeTime[1] = Time;

		ChatText = SEASON3B::FontHTML(Text, 0, true, false);
	}
	else
	{
		strcpy(c->Text[0], Text);
		c->LifeTime[0] = Time;

		if (c->LifeTime[1] > 0)
		{
			ChatText = "<font face='$NormalFont' size='12' color='#ffffff'><b>";
			ChatText += c->Text[1];
			ChatText += "</b><br><b>";
			ChatText += c->Text[0];
			ChatText += "</b></font>";
		}
		else
		{
			ChatText = SEASON3B::FontHTML(c->Text[0], 0, true, false);
		}
	}

	CHARACTER* pCharacter = c->Owner;

	if (gmProtect->m_RenderCharacterName && (pCharacter->GetKind() == KIND_PLAYER || pCharacter->GetKind() == KIND_MONSTER) && !ChatText.empty())
	{
		c->RemoveUIChat = true;
		pCharacter->AddUIChat(ChatText.c_str());
	}
#else
	if (Length >= (20 * g_pMultiLanguage->GetNumByteForOneCharUTF8()))
	{
		CutText(Text, c->Text[0], c->Text[1], Length);
		c->LifeTime[0] = Time;
		c->LifeTime[1] = Time;
	}
	else
	{
		strcpy(c->Text[0], Text);
		c->LifeTime[0] = Time;
	}

#endif // PLAYER_INFO_SYSTEM
}

void CGMHeadChat::AssignChat(char* ID, const char* Text, int Flag)
{
	for (int i = 0; i < MAX_CHARACTERS_CLIENT; i++)
	{
		CHARACTER* pCharacter = gmCharacters->GetCharacter(i);
		OBJECT* o = &pCharacter->Object;
		if (o->Live && (o->Kind == KIND_PLAYER || o->Kind == KIND_MONSTER))
		{
			if (strcmp(pCharacter->ID, ID) == NULL)
			{
				CreateChat(ID, Text, pCharacter, Flag);
				return;
			}
		}
	}
}

void CGMHeadChat::CreateChat(char* ID, const char* Text, CHARACTER* Owner, int Flag, int SetColor)
{
	OBJECT* o = &Owner->Object;

	if (!o->Live || !o->Visible)
		return;

	if (Text[0] == '\0' && Flag == 0 && SetColor == -1 &&
		Owner->GetKind() == KIND_MONSTER && gmProtect->ExibirSempre == 0)
	{
		// RenderBooleans only draws a monster name when it is targeted or hovered.
		const int index = gmCharacters->GetCharacterIndex(Owner);
		const bool attackTarget = Hero && Hero->AttackTime > 0 && Hero->TargetCharacter == index;
		if (index < 0 || (!attackTarget && (MouseOnWindow || GetHoveredChatCharacterIndex() != index)))
			return;
	}

	int Color;
	if (SetColor != -1)
	{
		Color = SetColor;
	}
	else
	{
		Color = Owner->PK;
		if (o->Kind == KIND_NPC)
		{
			Color = 0;
		}
	}

	CHARACTER* pCharacter = Owner;

	for (int i = 0; i < MAX_CHAT; i++)
	{
		CHAT* c = &Chat[i];

		if (c->Owner == Owner)
		{
			strcpy(c->ID, ID);
			c->Color = Color;

			AddGuildName(c, Owner);

#ifdef PLAYER_INFO_SYSTEM
			if (gmProtect->m_RenderCharacterName && (pCharacter->GetKind() == KIND_PLAYER || pCharacter->GetKind() == KIND_MONSTER))
			{
				pCharacter->AddUIInfo();

				pCharacter->SetIDColor();

				pCharacter->SetGensMark();

				pCharacter->SetGuildName();
			}
#endif // PLAYER_INFO_SYSTEM

			if (strlen(Text) == 0)
			{
				c->IDLifeTime = 10;
			}
			else
			{
				if (c->LifeTime[0] > 0)
				{
					strcpy(c->Text[1], c->Text[0]);
					c->LifeTime[1] = c->LifeTime[0];
				}

				c->Owner = Owner;

				AddChat(c, Text, Flag);
			}
			return;
		}
	}

	for (int i = 0; i < MAX_CHAT; i++)
	{
		CHAT* c = &Chat[i];

		if (c->IDLifeTime <= 0 && c->LifeTime[0] <= 0)
		{
			c->Owner = Owner;
			strcpy(c->ID, ID);
			c->Color = Color;
			AddGuildName(c, Owner);

#ifdef PLAYER_INFO_SYSTEM
			if (gmProtect->m_RenderCharacterName && (pCharacter->GetKind() == KIND_PLAYER || pCharacter->GetKind() == KIND_MONSTER))
			{
				pCharacter->AddUIInfo();

				pCharacter->SetIDColor();

				pCharacter->SetGensMark();

				pCharacter->SetGuildName();
			}
#endif // PLAYER_INFO_SYSTEM

			if (strlen(Text) == 0)
			{
				c->IDLifeTime = 100;
			}
			else
			{
				AddChat(c, Text, Flag);
			}
			return;
		}
	}
}



static bool HasClassicNpcName(CHARACTER* owner)
{
	return gmProtect->LookAndFeel == 2 && owner && owner->GetKind() == KIND_NPC;
}

namespace
{
	struct NpcInteraction
	{
		int index = -1;
		int key = -1;
		int npcClass = -1;
		int map = -1;
		DWORD requested = 0;
		const char* service = nullptr;
	};

	NpcInteraction npcTalk;

	const char* VisibleNpcService()
	{
		if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_NPCSHOP))
			return g_pNPCShop && g_pNPCShop->IsRepairShop() ? "Loja e reparo" : "Loja";
		if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_STORAGE)) return "Cofre";
		if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_MIXINVENTORY)) return "Combina\xC3\xA7\xC3\xA3o de itens";
		if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_NPCQUEST)) return "Miss\xC3\xB5""es";
		if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_NPCGUILDMASTER)) return "Criar guild";
		if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_DEVILSQUARE)) return "Entrada Devil Square";
		if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_BLOODCASTLE)) return "Entrada Blood Castle";
		if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_NPC_DIALOGUE)) return "Atendimento";
		return nullptr;
	}

	void UpdateNpcService()
	{
		if (npcTalk.index < 0) return;
		CHARACTER* npc = gmCharacters->GetCharacter(npcTalk.index);
		if (!g_pNewUISystem || !HasClassicNpcName(npc) || !npc->Object.Live ||
			npc->Key != npcTalk.key || npc->MonsterIndex != npcTalk.npcClass || World != npcTalk.map)
		{
			npcTalk = NpcInteraction();
			return;
		}

		const char* service = VisibleNpcService();
		if (!service)
		{
			// The talk reply may arrive several frames after the click.
			if (npcTalk.service || GetTickCount() - npcTalk.requested >= 3000)
				npcTalk = NpcInteraction();
			return;
		}
		npcTalk.service = service;
		if (npc->Object.Visible)
			gmHeadChat->CreateChat(npc->ID, "", npc);
	}

	const char* NpcServiceFor(CHARACTER* owner)
	{
		return npcTalk.service && gmCharacters->GetCharacter(npcTalk.index) == owner
			? npcTalk.service : nullptr;
	}
}

void RememberNpcTalk(int index, CHARACTER* npc)
{
	npcTalk = NpcInteraction();
	if (index < 0 || !HasClassicNpcName(npc)) return;
	npcTalk.index = index;
	npcTalk.key = npc->Key;
	npcTalk.npcClass = npc->MonsterIndex;
	npcTalk.map = World;
	npcTalk.requested = GetTickCount();
}

static void RenderClassicNpcName(CHARACTER* owner, int center, LONG& y, const char* name, int lineHeight)
{
	const HFONT savedFont = g_pRenderText->GetFont();
	g_pRenderText->SetFont(GetClassicPlayerNameFont());
	g_pRenderText->RenderTextClipped(center, y, name, 0, lineHeight, RT3_WRITE_CENTER);
	if (const char* service = NpcServiceFor(owner))
	{
		const DWORD savedColor = g_pRenderText->GetTextColor();
		g_pRenderText->SetTextColor(255, 215, 115, 255);
		y += lineHeight;
		g_pRenderText->RenderTextClipped(center, y, service, 0, lineHeight, RT3_WRITE_CENTER);
		g_pRenderText->SetTextColor(savedColor);
	}
	g_pRenderText->SetFont(savedFont);
}

void CGMHeadChat::SetBooleanPosition(CHAT* c)
{
	CHARACTER* pCharacter = c->Owner;

#ifdef PLAYER_INFO_SYSTEM
	if (gmProtect->m_RenderCharacterName && (pCharacter->GetKind() == KIND_PLAYER || pCharacter->GetKind() == KIND_MONSTER))
	{
		pCharacter->UpdatePosition(-1);
	}
	else
	{
		BOOL bResult[5];
		SIZE Size[5];
		memset(&Size[0], 0, sizeof(SIZE) * 5);

		if (g_isCharacterBuff((&pCharacter->Object), eBuff_GMEffect) || (pCharacter->CtlCode == CTLCODE_20OPERATOR) || (pCharacter->CtlCode == CTLCODE_08OPERATOR))
		{
			g_pRenderText->SetFont(g_hFontBold);
			bResult[0] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->ID, lstrlen(c->ID), &Size[0]);
			g_pRenderText->SetFont(g_hFont);
		}
		else
		{
			bResult[0] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->ID, lstrlen(c->ID), &Size[0]);
		}

		bResult[1] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->Text[0], lstrlen(c->Text[0]), &Size[1]);
		bResult[2] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->Text[1], lstrlen(c->Text[1]), &Size[2]);
		bResult[3] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->Union, lstrlen(c->Union), &Size[3]);
		bResult[4] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->Guild, lstrlen(c->Guild), &Size[4]);

		Size[0].cx += 3;

		if (c->LifeTime[1] > 0)
			c->Width = max(max(max(Size[0].cx, Size[1].cx), max(Size[2].cx, Size[3].cx)), Size[4].cx);

		else if (c->LifeTime[0] > 0)
			c->Width = max(max(Size[0].cx, Size[1].cx), max(Size[3].cx, Size[4].cx));
		else
			c->Width = max(max(Size[0].cx, Size[3].cx), Size[4].cx);
		c->Height = FontHeight * (bResult[0] + bResult[1] + bResult[2] + bResult[3] + bResult[4]);

		if (lstrlen(c->szShopTitle) > 0)
		{
			SIZE sizeT[2];
			g_pRenderText->SetFont(g_hFontBold);

			if (g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->szShopTitle, lstrlen(c->szShopTitle), &sizeT[0]) && g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), GlobalText[1104], lstrlen(GlobalText[1104]), &sizeT[1]))
			{
				if (c->Width < sizeT[0].cx + sizeT[1].cx)
					c->Width = sizeT[0].cx + sizeT[1].cx;
				c->Height += max(sizeT[0].cy, sizeT[1].cy);
			}
			g_pRenderText->SetFont(g_hFont);
		}
	}
#else
	BOOL bResult[5];
	SIZE Size[5];
	memset(&Size[0], 0, sizeof(SIZE) * 5);

	if (g_isCharacterBuff((&pCharacter->Object), eBuff_GMEffect) || (pCharacter->CtlCode == CTLCODE_20OPERATOR) || (pCharacter->CtlCode == CTLCODE_08OPERATOR))
	{
		g_pRenderText->SetFont(g_hFontBold);
		bResult[0] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->ID, lstrlen(c->ID), &Size[0]);
		g_pRenderText->SetFont(g_hFont);
	}
	else
	{
		bResult[0] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->ID, lstrlen(c->ID), &Size[0]);
	}

	if (gmProtect->m_RenderCharacterName && (pCharacter->GetKind() == KIND_PLAYER || pCharacter->GetKind() == KIND_MONSTER))
	{
		bResult[1] = GMFontLayer->_GetTextExtentPoint32(c->Text[0], lstrlen(c->Text[0]), &Size[1]);
		bResult[2] = GMFontLayer->_GetTextExtentPoint32(c->Text[1], lstrlen(c->Text[1]), &Size[2]);
		bResult[3] = GMFontLayer->_GetTextExtentPoint32(c->Union, lstrlen(c->Union), &Size[3]);
		bResult[4] = GMFontLayer->_GetTextExtentPoint32(c->Guild, lstrlen(c->Guild), &Size[4]);
	}
	else
	{
		bResult[1] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->Text[0], lstrlen(c->Text[0]), &Size[1]);
		bResult[2] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->Text[1], lstrlen(c->Text[1]), &Size[2]);
		bResult[3] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->Union, lstrlen(c->Union), &Size[3]);
		bResult[4] = g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->Guild, lstrlen(c->Guild), &Size[4]);
	}

	Size[0].cx += 3;

	if (c->LifeTime[1] > 0)
		c->Width = max(max(max(Size[0].cx, Size[1].cx), max(Size[2].cx, Size[3].cx)), Size[4].cx);
	else if (c->LifeTime[0] > 0)
		c->Width = max(max(Size[0].cx, Size[1].cx), max(Size[3].cx, Size[4].cx));
	else
		c->Width = max(max(Size[0].cx, Size[3].cx), Size[4].cx);

	c->Height = FontHeight * (bResult[0] + bResult[1] + bResult[2] + bResult[3] + bResult[4]);

	if (lstrlen(c->szShopTitle) > 0)
	{
		SIZE sizeT[2];
		g_pRenderText->SetFont(g_hFontBold);

		if (g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->szShopTitle, lstrlen(c->szShopTitle), &sizeT[0]) 
			&& g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), GlobalText[1104], lstrlen(GlobalText[1104]), &sizeT[1]))
		{
			if (c->Width < sizeT[0].cx + sizeT[1].cx)
				c->Width = sizeT[0].cx + sizeT[1].cx;
			c->Height += max(sizeT[0].cy, sizeT[1].cy);
		}
		g_pRenderText->SetFont(g_hFont);
	}
#endif // PLAYER_INFO_SYSTEM
	// Measure before centering, collision checks and screen-edge clamping.
	if (pCharacter && pCharacter->GetKind() == KIND_NPC && c->ID[0])
	{
		const HFONT saved = g_pRenderText->GetFont();
		g_pRenderText->SetFont(GetClassicPlayerNameFont());
		SIZE extent = {};
		if (g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), c->ID, lstrlen(c->ID), &extent))
		{
			c->Width = (std::max)(static_cast<int>(c->Width), static_cast<int>(extent.cx) + 2);
			c->Height += (std::max)(0, static_cast<int>(extent.cy) + 2 - FontHeight);
		}
		if (const char* service = NpcServiceFor(pCharacter))
		{
			SIZE role = {};
			g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), service, lstrlen(service), &role);
			c->Width = (std::max)(static_cast<int>(c->Width), static_cast<int>(role.cx) + 2);
			c->Height += (std::max)(FontHeight, static_cast<int>(role.cy) + 2);
		}
		g_pRenderText->SetFont(saved);
	}
}


void CGMHeadChat::RenderBooleans()
{
	const int previousPlayerLabel = HoveredPlayerLabel();
	labelCount = 0;
	lastLabels = GetTickCount();
	labelMap = World;
	hoveredOffice = nullptr;
	g_pRenderText->SetFont(g_hFont);
	UpdateNpcService();

	int visibleHeadChatCount = 0;
	for (int i = 0; i < MAX_CHAT; i++)
	{
		CHAT* countChat = &Chat[i];
		CHARACTER* countCharacter = countChat->Owner;
		if (countCharacter && countCharacter != Hero && countCharacter->Object.Live && countCharacter->Object.Visible &&
			(countCharacter->GetKind() == KIND_PLAYER || countCharacter->GetKind() == KIND_MONSTER))
		{
			++visibleHeadChatCount;
		}
	}

	if (visibleHeadChatCount < 16)
		g_CrowdHeadChatLodEnabled = false;
	else if (ClientFrameRate::DetailRate(FPS) < 53.0f || visibleHeadChatCount >= 32)
		g_CrowdHeadChatLodEnabled = true;
	else if (ClientFrameRate::DetailRate(FPS) > 58.0f)
		g_CrowdHeadChatLodEnabled = false;

	// Resolve the hovered body once per frame. The old loop requested the same
	// result once for every active plate.
	const int hoveredCharacter = MouseOnWindow ? -1 : GetHoveredChatCharacterIndex();
	const int hoveredPlayer = previousPlayerLabel >= 0 ? previousPlayerLabel : GetHoveredPlayerHeadIndex();

	// Filter first and only calculate terrain/projection/text bounds for plates
	// that will really be drawn. With many players or monsters most plates are
	// intentionally hidden, so projecting all 120 slots was wasted work.
	for (int i = 0; i < MAX_CHAT; i++)
	{
		CHAT* ci = &Chat[i];
		if (ci->IDLifeTime <= 0 && ci->LifeTime[0] <= 0)
			continue;

		CHARACTER* pCharacter = ci->Owner;

		// === FILTRO DE EXIBICAO ===
		if (pCharacter != NULL)
		{
			int iCharIndex = gmCharacters->GetCharacterIndex(pCharacter);
			bool bIsPlayer = (pCharacter->GetKind() == KIND_PLAYER);
			bool bIsMonster = (pCharacter->GetKind() == KIND_MONSTER);
			// While another body is under the cursor, its identity/health takes
			// priority over the local player's speaking name balloon.
			bool bOtherCharacterHovered = (hoveredPlayer >= 0 && hoveredPlayer != iCharIndex);
			bool bIsSpeaking = (bIsPlayer && ci->LifeTime[0] > 0 && !bOtherCharacterHovered);
			bool bIsAttackTarget = (Hero != NULL && pCharacter != Hero &&
				Hero->AttackTime > 0 && Hero->TargetCharacter == iCharIndex);
			bool bIsMouseOver = ((bIsPlayer ? hoveredPlayer : hoveredCharacter) == iCharIndex);

			if (g_CrowdHeadChatLodEnabled && IsCrowdHeadChatFar(pCharacter) && !NpcServiceFor(pCharacter))
			{
				if (!bIsAttackTarget && !bIsMouseOver && !bIsSpeaking)
				{
					continue;
				}
			}

			// ExibirSempre / ExibirSoParty so controla jogador, mob e boss.
			// NPC, lojas e outros objetos continuam no comportamento original.
			if (bIsPlayer || bIsMonster)
			{
				bool bExibirSempre = (gmProtect->ExibirSempre != 0);
				bool bExibirSoParty = (!bExibirSempre && gmProtect->ExibirSoParty != 0 && bIsPlayer);
				bool bIsPartyMember = false;

				if (bExibirSoParty)
				{
					for (int p = 0; p < MAX_PARTYS; p++)
					{
						if (Party[p].index > 0 && Party[p].index == iCharIndex)
						{
							bIsPartyMember = true;
							break;
						}
					}
				}

				bool bMostraSempreEsse = bExibirSempre || (bExibirSoParty && bIsPartyMember);

				// Ao falar, o jogador conserva somente sua identificacao normal
				// (nome e, quando houver, logo/nome da guild). HP/SD continua
				// obedecendo ao alvo, mouse e opcoes do MainInfo.
				if (!bMostraSempreEsse && !bIsSpeaking)
				{
					if ((!bIsAttackTarget || bIsPlayer) && !bIsMouseOver)
						continue;
				}
			}
		}
		// === FIM DO FILTRO ===

		vec3_t Position;
		int ScreenX = 0;
		int ScreenY = 0;
		float add_boundin = 0.0f;

		if (pCharacter != NULL)
		{
			OBJECT* o = &pCharacter->Object;

			if (gmProtect->m_RenderCharacterName &&
				(pCharacter->GetKind() == KIND_PLAYER || pCharacter->GetKind() == KIND_MONSTER))
			{
				if ((o->Type >= MODEL_LITTLESANTA && o->Type <= MODEL_LITTLESANTA_END) ||
					o->Type == MODEL_MERCHANT_MAN)
					add_boundin += 50.f;
				else
					add_boundin += 90.f;
			}
			else
			{
				if ((o->Type >= MODEL_LITTLESANTA && o->Type <= MODEL_LITTLESANTA_END) ||
					o->Type == MODEL_MERCHANT_MAN)
					add_boundin += 20.f;
				else
					add_boundin += 40.f;
			}

			Vector(o->Position[0], o->Position[1],
				o->Position[2] + o->BoundingBoxMax[2] + add_boundin, Position);
			Position[2] = RequestTerrainHeight(o->Position[0], o->Position[1]) +
				o->BoundingBoxMax[2] + add_boundin;
			Projection2(Position, &ScreenX, &ScreenY);
		}
		else
		{
			Projection2(ci->Position, &ScreenX, &ScreenY);
		}

		SetBooleanPosition(ci);
		ci->x = ScreenX - (ci->Width * 0.5f);
		ci->y = ScreenY - ci->Height;

		// Fit to screen - s? pra chats sem dono
		if (gmProtect->m_RenderCharacterName == 0 ||
			(gmProtect->m_RenderCharacterName && (pCharacter == NULL || !(pCharacter->GetKind() == KIND_PLAYER || pCharacter->GetKind() == KIND_MONSTER))))
		{
			if (ci->x < 0)
				ci->x = 0;
			if (ci->x >= (int)WindowWidth - ci->Width)
				ci->x = WindowWidth - ci->Width;
			if (ci->y < 0)
				ci->y = 0;
			if (ci->y >= (int)WindowHeight - ci->Height)
				ci->y = WindowHeight - ci->Height;
		}

		RenderBoolean(ci->x, ci->y, ci);
	}
	DrawOfficeTooltip();
}

void RenderGensMark(BYTE _GensInfluence, BYTE _GensRankInfo, int _ScreenX, int _ScreenY)
{
	if (g_pOption != NULL && !g_pOption->IsRankInfoEnabled()) return;
	if (_GensInfluence == GENS_TYPE_NONE || _GensRankInfo <= 0 || _GensRankInfo > 14)
	{
		return;
	}
	float u, v, uw, vh;

	int _ImgIndex = (14 - _GensRankInfo);

	if (_GensInfluence == GENS_TYPE_BARNERT)
	{
		switch (_ImgIndex)
		{
		case 0:
			u = 312, v = 129, uw = 362, vh = 198;
			break;
		case 1:
			u = 468, v = 129, uw = 518, vh = 198;
			break;
		case 2:
			u = 416, v = 129, uw = 466, vh = 198;
			break;
		case 3:
			u = 364, v = 129, uw = 414, vh = 198;
			break;
		case 4:
			u = 208, v = 129, uw = 258, vh = 198;
			break;
		case 5:
			u = 333, v = 0, uw = 383, vh = 69;
			break;
		case 6:
			u = 645, v = 0, uw = 695, vh = 69;
			break;
		case 7:
			u = 260, v = 129, uw = 310, vh = 198;
			break;
		case 8:
			u = 801, v = 0, uw = 851, vh = 69;
			break;
		case 9:
			u = 853, v = 0, uw = 903, vh = 69;
			break;
		case 10:
			u = 905, v = 0, uw = 955, vh = 69;
			break;
		case 11:
			u = 697, v = 0, uw = 747, vh = 69;
			break;
		case 12:
			u = 957, v = 0, uw = 1007, vh = 69;
			break;
		case 13:
			u = 52, v = 129, uw = 102, vh = 198;
			break;
		default:
			u = 312, v = 129, uw = 362, vh = 198;
			break;
		}
	}
	else
	{
		switch (_ImgIndex)
		{
		case 0:
			u = 104, v = 129, uw = 154, vh = 198;
			break;
		case 1:
			u = 156, v = 129, uw = 206, vh = 198;
			break;
		case 2:
			u = 749, v = 0, uw = 799, vh = 69;
			break;
		case 3:
			u = 0, v = 129, uw = 50, vh = 198;
			break;
		case 4:
			u = 593, v = 0, uw = 643, vh = 69;
			break;
		case 5:
			u = 385, v = 0, uw = 435, vh = 69;
			break;
		case 6:
			u = 541, v = 0, uw = 591, vh = 69;
			break;
		case 7:
			u = 177, v = 0, uw = 227, vh = 69;
			break;
		case 8:
			u = 229, v = 0, uw = 279, vh = 69;
			break;
		case 9:
			u = 73, v = 0, uw = 123, vh = 69;
			break;
		case 10:
			u = 125, v = 0, uw = 175, vh = 69;
			break;
		case 11:
			u = 281, v = 0, uw = 331, vh = 69;
			break;
		case 12:
			u = 437, v = 0, uw = 487, vh = 69;
			break;
		case 13:
			u = 489, v = 0, uw = 539, vh = 69;
			break;
		default:
			u = 104, v = 129, uw = 154, vh = 198;
			break;
		}
	}
	jpexs::Renderjpexs_dds(IMAGE_HUD_PLAYER, scale_jpexs(_ScreenX, -2100), scale_jpexs(_ScreenY, -1060), 51, 74, u, v, uw, vh);
}

HFONT GetWorldHeadLabelFont(bool guild);

static void RenderPlayerHeadName(int x, int y, const char* text, int lineHeight, bool isOperator, const CHARACTER* character)
{
	static HFONT font = CreateFontA(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
		DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");

	const bool classicLook = gmProtect->LookAndFeel == 2;
	const bool illustrated = UsesIllustratedPlayerHeadStatus();
	const HFONT nameFont = illustrated ? GetWorldHeadLabelFont(false) :
		(classicLook ? GetClassicPlayerNameFont() : font);
	const DWORD color = g_pRenderText->GetTextColor();
	const DWORD background = g_pRenderText->GetBgColor();
	g_pRenderText->SetFont(nameFont ? nameFont : g_hFontBold);
	g_pRenderText->SetBgColor(0);
	const ThinTextOutline playerOutline(true);
	g_pRenderText->SetTextColor(classicLook && isOperator ? RGBA(100, 250, 250, 255) :
		illustrated && isOperator ? RGBA(255, 223, 165, 255) : RGBA(255, 255, 255, 255));
	g_pRenderText->RenderTextClipped(x, y, text, 0, lineHeight, RT3_WRITE_CENTER);
	if (illustrated && isOperator)
	{
		SIZE textSize = {};
		g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), text, lstrlen(text), &textSize);
		const bool admin = character->CtlCode == CTLCODE_20OPERATOR;
		const char* badge = admin ? "ADM" : "GM";
		g_pRenderText->SetFont(g_hFontBold);
		SIZE badgeSize = {};
		g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), badge, lstrlen(badge), &badgeSize);
		const int badgeWidth = badgeSize.cx + 6;
		const int badgeX = x - (textSize.cx + 1) / 2 - badgeWidth - 5;
		g_pRenderText->SetBgColor(30, 18, 28, 230);
		g_pRenderText->SetTextColor(admin ? RGBA(255, 175, 200, 255) : RGBA(255, 216, 144, 255));
		g_pRenderText->RenderTextClipped(badgeX, y, badge, badgeWidth, lineHeight, RT3_SORT_CENTER);
	}
	g_pRenderText->SetTextColor(color);
	g_pRenderText->SetBgColor(background);
	g_pRenderText->SetFont(g_hFont);
}

static HFONT GetIllustratedGuildFont()
{
	return GetWorldHeadLabelFont(true);
}

static bool IsOtherGuildMember(CHARACTER* player)
{
	if (!Hero || !player || player == Hero || player->Key == Hero->Key || player->GetKind() != KIND_PLAYER)
		return false;

	const int mark = Hero->GuildMarkIndex;
	return Hero->GuildStatus != G_NONE && player->GuildStatus != G_NONE
		&& mark >= 0 && mark < MAX_MARKS && mark != MARK_EDIT
		&& player->GuildMarkIndex == mark && GuildMark[mark].Key != -1
		&& GuildMark[mark].GuildName[0] != 0;
}

static const DWORD GuildMateLabelColor = RGBA(56, 255, 83, 255);

static void RenderAlignedGuildMark(CHAT* chat, int centerX, int nameY, int topY, int lineHeight)
{
	CHARACTER* character = chat->Owner;
	if (character->GuildStatus == G_NONE || character->GuildMarkIndex == -1 ||
		(g_pOption && !g_pOption->IsGuildLogoNameEnabled()))
		return;

	if (UsesIllustratedPlayerHeadStatus() && chat->Guild[0])
	{
		g_pRenderText->SetFont(GetIllustratedGuildFont());
		SIZE textSize = {};
		g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), chat->Guild, lstrlen(chat->Guild), &textSize);
		g_pRenderText->SetFont(g_hFont);
		constexpr float markSize = 11.f;
		const float left = centerX - textSize.cx * 0.5f - markSize - 3.f;
		const float top = nameY - lineHeight + (lineHeight - markSize) * 0.5f;
		CreateGuildMark(character->GuildMarkIndex, true);
		RenderBitmap(BITMAP_GUILD, left, top, markSize, markSize, 0.f, 0.f, 1.f, 1.f, false, false);
		return;
	}

	float width = GetPlayerHeadStatusWidthPixels();
	for (const char* text : {chat->Guild, chat->Union})
	{
		if (!text || !*text)
			continue;
		SIZE textSize = {};
		g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), text, lstrlen(text), &textSize);
		width = (std::max)(width, static_cast<float>(textSize.cx));
	}
	constexpr float markSize = 16.f;
	constexpr float gap = 2.f;
	const float left = (centerX - width * 0.5f) / g_fScreenRate_x - gap - markSize;
	const float top = (topY + nameY + lineHeight) * 0.5f / g_fScreenRate_y - markSize * 0.5f;
	CreateGuildMark(character->GuildMarkIndex, true);
	RenderBitmap(BITMAP_GUILD, left, top, markSize, markSize, 0.f, 0.f, 1.f, 1.f);
}

static void RenderLook2GuildLine(CHARACTER* player, const char* text, int x, int y, int height)
{
	const HFONT saved = g_pRenderText->GetFont();
	const DWORD fg = g_pRenderText->GetTextColor(), bg = g_pRenderText->GetBgColor();
	g_pRenderText->SetFont(GetClassicPlayerNameFont());
	g_pRenderText->SetBgColor(0);

	const bool sameGuild = IsOtherGuildMember(player);
	g_pRenderText->SetTextColor(sameGuild ? GuildMateLabelColor : RGBA(255, 225, 160, 255));
	const ThinTextOutline stroke(true);
	g_pRenderText->RenderTextClipped(x, y, text, 0, height, RT3_WRITE_CENTER);
	DrawGuildOffice(player, x, y, height, text);
	g_pRenderText->SetFont(saved);
	g_pRenderText->SetTextColor(fg);
	g_pRenderText->SetBgColor(bg);
}

void CGMHeadChat::RenderBoolean(int x, int y, CHAT* c)
{
	CHARACTER* pCharacter = c->Owner;

	if (g_isCharacterBuff((&pCharacter->Object), eBuff_CrywolfNPCHide))
	{
		return;
	}

	if (pCharacter != Hero && battleCastle::IsBattleCastleStart() == true && g_isCharacterBuff((&pCharacter->Object), eBuff_Cloaking))
	{
		if ((Hero->EtcPart == PARTS_ATTACK_KING_TEAM_MARK || Hero->EtcPart == PARTS_ATTACK_TEAM_MARK))
		{
			if (!(pCharacter->EtcPart == PARTS_ATTACK_KING_TEAM_MARK || pCharacter->EtcPart == PARTS_ATTACK_TEAM_MARK))
			{
				return;
			}
		}
		else if ((Hero->EtcPart == PARTS_ATTACK_KING_TEAM_MARK2 || Hero->EtcPart == PARTS_ATTACK_TEAM_MARK2))
		{
			if (!(pCharacter->EtcPart == PARTS_ATTACK_KING_TEAM_MARK2 || pCharacter->EtcPart == PARTS_ATTACK_TEAM_MARK2))
			{
				return;
			}
		}
		else if ((Hero->EtcPart == PARTS_ATTACK_KING_TEAM_MARK3 || Hero->EtcPart == PARTS_ATTACK_TEAM_MARK3))
		{
			if (!(pCharacter->EtcPart == PARTS_ATTACK_KING_TEAM_MARK3 || pCharacter->EtcPart == PARTS_ATTACK_TEAM_MARK3))
			{
				return;
			}
		}
		else if ((Hero->EtcPart == PARTS_DEFENSE_KING_TEAM_MARK || Hero->EtcPart == PARTS_DEFENSE_TEAM_MARK))
		{
			if (!(pCharacter->EtcPart == PARTS_DEFENSE_KING_TEAM_MARK || pCharacter->EtcPart == PARTS_DEFENSE_TEAM_MARK))
			{
				return;
			}
		}
	}

	EnableAlphaTest();
	glColor3f(1.f, 1.f, 1.f);

	if (FontHeight > 32)
		FontHeight = 32;

	POINT RenderPos = { x, y };
	SIZE RenderBoxSize = { c->Width, c->Height };
	// O nome do monstro deve usar a mesma ancora 3D da barra de HP. A caixa de
	// chat (x/c->Width) varia conforme o texto e deslocava ou cortava nomes longos.
	int monsterNameCenterX = x;
	int monsterBarY = y;
	int iLineHeight = FontHeight;
	const bool alignPlayer = pCharacter->GetKind() == KIND_PLAYER &&
		pCharacter->Object.Type == MODEL_PLAYER && !IsShopInViewport(pCharacter) &&
		g_fScreenRate_x > 0.f && g_fScreenRate_y > 0.f;
	int playerBarX = x;
	int playerBarY = y;
	if (alignPlayer)
		GetHeadStatusAnchor(pCharacter, gmCharacters->GetCharacterIndex(pCharacter), playerBarX, playerBarY);
	if (alignPlayer)
		iLineHeight = (std::max)(15, iLineHeight);
	const int gap = alignPlayer ? (std::max)(1, static_cast<int>(2.f * g_fScreenRate_y + 0.5f)) : 0;
	if (alignPlayer && gmProtect->LookAndFeel == 2)
	{
		const int slot = gmCharacters->GetCharacterIndex(pCharacter);
		const int nameTop = playerBarY - gap - iLineHeight;
		const HFONT previousFont = g_pRenderText->GetFont();
		g_pRenderText->SetFont(GetClassicPlayerNameFont());
		RecordPlayerLabel(pCharacter, slot, playerBarX, nameTop, iLineHeight, c->ID, false);
		if (c->Guild[0] && HasGuildIdentity(pCharacter))
			RecordPlayerLabel(pCharacter, slot, playerBarX, nameTop - iLineHeight, iLineHeight, c->Guild,
				ReadGuildOffice(pCharacter->GuildStatus) != nullptr);
		g_pRenderText->SetFont(previousFont);
	}
	if (pCharacter->GetKind() == KIND_MONSTER)
	{
		RenderBoxSize.cx = 40;
		const int characterIndex = gmCharacters->GetCharacterIndex(pCharacter);
		if (characterIndex >= 0)
		{
			pCharacter->UpdatePosition(characterIndex, monsterNameCenterX, monsterBarY);
		}
	}

	if (gmProtect->m_RenderCharacterName && (pCharacter->GetKind() == KIND_PLAYER || pCharacter->GetKind() == KIND_MONSTER))
	{
		bool bGmMode = false;

		iLineHeight = alignPlayer ? (std::max)(15, GMFontLayer->getmetrics()) : GMFontLayer->getmetrics();

		if (::IsStrifeMap(gMapManager->currentMap) && Hero->m_byGensInfluence != pCharacter->m_byGensInfluence && !::IsGMCharacter())
		{
			if (!pCharacter->m_nContributionPoint)
			{
				return;
			}

			int _TempX = (int)(c->x + c->Width * 0.5f + 20.0f);

			if (pCharacter->m_byGensInfluence == 1 || pCharacter->m_byGensInfluence == 2)
			{
				if (g_pOption == NULL || g_pOption->IsRankInfoEnabled()) g_pNewUIGensRanking->RanderMark(_TempX / g_fScreenRate_x, y / g_fScreenRate_y, pCharacter->m_byGensInfluence, pCharacter->m_byRankIndex, SEASON3B::CNewUIGensRanking::MARK_BOOLEAN, (float)RenderPos.y / g_fScreenRate_y);
			}
		}

		if (g_isCharacterBuff((&pCharacter->Object), eBuff_GMEffect) || (pCharacter->CtlCode == CTLCODE_20OPERATOR) || (pCharacter->CtlCode == CTLCODE_08OPERATOR))
		{
			bGmMode = true;
		}

		RenderPos.x += (RenderBoxSize.cx * 0.5);
		RenderPos.y -= iLineHeight;
		if (alignPlayer)
		{
			RenderPos.x = playerBarX;
			RenderPos.y = playerBarY - gap - iLineHeight;
		}
		if (pCharacter->GetKind() == KIND_MONSTER)
		{
			// Encosta o nome na barra de vida sem sobrepor o texto.
			RenderPos.y += (iLineHeight + 1);
		}

		if (pCharacter->GetKind() == KIND_PLAYER && MODEL_PLAYER == pCharacter->Object.Type)
		{
			if (gmProtect->RenderGuildLogo == 1 && (g_pOption == NULL || g_pOption->IsGuildLogoNameEnabled()))
			{
				if (pCharacter->GuildStatus != G_NONE && pCharacter->GuildMarkIndex != -1)
				{
					if (alignPlayer)
						RenderAlignedGuildMark(c, RenderPos.x, RenderPos.y,
							c->Guild[0] ? RenderPos.y - iLineHeight : RenderPos.y, iLineHeight);
					else
					{
						CreateGuildMark(pCharacter->GuildMarkIndex, true);
						RenderBitmap(BITMAP_GUILD, (float)RenderPos.x + 60.f, (float)(RenderPos.y - iLineHeight) + 5, 32.f, 32.f, 0.0, 0.0, 1.f, 1.f, false, false);
					}
				}
			}

			if (pCharacter->m_byGensInfluence != GENS_TYPE_NONE)
			{
				RenderGensMark(pCharacter->m_byGensInfluence, pCharacter->m_byRankIndex, RenderPos.x, (RenderPos.y + iLineHeight));
			}
		}

		g_pRenderText->SetTextColor((pCharacter->GetKind() == KIND_MONSTER) ? GetMonsterDifficultyNameColor(pCharacter) : pCharacter->GetColorID());
		if (pCharacter->GetKind() == KIND_MONSTER)
		{
			g_pRenderText->SetBgColor(0, 0, 0, 0);
			g_pRenderText->SetFont(g_hMonsterFont);
		}

		char monsterDisplayName[128];
		const char* displayName = c->ID;
		const ThinTextOutline npcOutline(pCharacter->GetKind() == KIND_NPC);
		if (pCharacter->GetKind() == KIND_MONSTER)
		{
			sprintf_s(monsterDisplayName, sizeof(monsterDisplayName), "%s Lv.%d", c->ID, pCharacter->MonsterLevel);
			displayName = monsterDisplayName;
		}

		const int monsterNameWidth = (pCharacter->GetKind() == KIND_MONSTER) ? 128 : 0;
		const int monsterNameX = (pCharacter->GetKind() == KIND_MONSTER) ? monsterNameCenterX : RenderPos.x;
		const int monsterNameY = (pCharacter->GetKind() == KIND_MONSTER) ? (monsterBarY - iLineHeight + 4) : RenderPos.y;

		// O nome dos monstros e desenhado junto da barra em ZzzInterface.cpp,
		// usando exatamente a mesma ancora 3D. Aqui permanecem apenas jogadores.
		if (pCharacter->GetKind() != KIND_MONSTER)
		{
			if (alignPlayer)
			{
				RenderPlayerHeadName(RenderPos.x, RenderPos.y, displayName, iLineHeight, bGmMode, pCharacter);
			}
			else if (GMProtect->IsRenderWave(displayName))
			{
				GMFontLayer->RenderWave(monsterNameX, monsterNameY, displayName, monsterNameWidth, iLineHeight, RT3_WRITE_CENTER, NULL);
			}
			else
			{
				GMFontLayer->RenderText(monsterNameX, monsterNameY, displayName, monsterNameWidth, iLineHeight, RT3_WRITE_CENTER);
			}
		}
		if (pCharacter->GetKind() == KIND_MONSTER)
		{
			g_pRenderText->SetFont(g_hFont);
		}
		RenderPos.y -= iLineHeight;

		if (c->Guild[0] && alignPlayer && ClassicGuildPlayer(pCharacter))
		{
			RenderLook2GuildLine(pCharacter, c->Guild, RenderPos.x, RenderPos.y, iLineHeight);
		}
		else if (c->Guild && c->Guild[0])
		{
			const bool sameGuild = IsOtherGuildMember(pCharacter);
			if (alignPlayer && UsesIllustratedPlayerHeadStatus())
			{
				g_pRenderText->SetFont(GetIllustratedGuildFont());
				g_pRenderText->SetBgColor(0);
				g_pRenderText->SetTextColor(sameGuild ? GuildMateLabelColor : RGBA(255, 222, 90, 255));
				g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, c->Guild, 0, iLineHeight, RT3_WRITE_CENTER);
				g_pRenderText->SetFont(g_hFont);
			}
			else
			{
				const DWORD normalColor = alignPlayer ? RGBA(255, 225, 160, 255) : pCharacter->GetRelationShipTextColor();
			g_pRenderText->SetTextColor(sameGuild ? GuildMateLabelColor : normalColor);
				GMFontLayer->RenderText(RenderPos.x, RenderPos.y, c->Guild, 0, iLineHeight, RT3_WRITE_CENTER);
			}
		}

		RenderPos.y -= iLineHeight;

#if MAIN_UPDATE <= 303
		if (pCharacter->GetKind() == KIND_PLAYER)
		{
			int iSelectedCharacter = gmCharacters->GetCharacterIndex(pCharacter);

			if (SelectedCharacter != -1 && iSelectedCharacter == SelectedCharacter)
			{
				g_pBuffWindow->RenderBuffStatus(RenderPos.x / g_fScreenRate_x, RenderPos.y / g_fScreenRate_y, &pCharacter->Object);
			}
		}
#endif

		DWORD dwTextColor[2];
		BYTE byAlpha[2] = { 255, 255 };

		if (c->LifeTime[0] > 0 && c->LifeTime[0] < 10)
		{
			byAlpha[0] = 128;
		}
		if (c->LifeTime[1] > 0 && c->LifeTime[1] < 10)
		{
			byAlpha[1] = 128;
		}

		if (bGmMode && pCharacter->GetKind() != KIND_MONSTER)
		{
			dwTextColor[0] = RGBA(250, 200, 50, byAlpha[0]);
			dwTextColor[1] = RGBA(250, 200, 50, byAlpha[1]);
		}
		else
		{
			dwTextColor[0] = RGBA(230, 220, 200, byAlpha[0]);
			dwTextColor[1] = RGBA(230, 220, 200, byAlpha[1]);
		}

		if (c->LifeTime[1] > 0 || c->LifeTime[0] > 0)
		{
			float RenderPosY = RenderPos.y;
			float RenderPosX = RenderPos.x;
			float RenderSizeY = (iLineHeight * 2);
			float RenderSizeX = (RenderBoxSize.cx + 16.f);

			if (c->LifeTime[1] > 0)
			{
				RenderSizeY += iLineHeight;
			}
			RenderPosX -= (RenderSizeX / 2.f);
			RenderPosY -= (RenderSizeY / 2.f);

			g_pNameWindow->RenderTooltip(RenderPosX, RenderPosY, RenderSizeX, RenderSizeY);
		}

		if (c->LifeTime[1] > 0)
		{
			g_pRenderText->SetTextColor(dwTextColor[0]);
			GMFontLayer->RenderText(RenderPos.x, RenderPos.y, c->Text[0], 0, iLineHeight, RT3_WRITE_CENTER);

			RenderPos.y -= iLineHeight;
			g_pRenderText->SetTextColor(dwTextColor[1]);
			GMFontLayer->RenderText(RenderPos.x, RenderPos.y, c->Text[1], 0, iLineHeight, RT3_WRITE_CENTER);
		}
		else if (c->LifeTime[0] > 0)
		{
			RenderPos.y -= (iLineHeight / 2.f);
			g_pRenderText->SetTextColor(dwTextColor[0]);
			GMFontLayer->RenderText(RenderPos.x, RenderPos.y, c->Text[0], 0, iLineHeight, RT3_WRITE_CENTER);
		}
	}
	else
	{
		if (IsShopInViewport(pCharacter))
		{
			SIZE TextSize;
			g_pRenderText->SetFont(g_hFontBold);
			g_pRenderText->SetBgColor(GetShopBGColor(pCharacter));

			g_pRenderText->SetTextColor(GetShopTextColor(pCharacter));
			g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, GlobalText[1104], 0, iLineHeight, RT3_SORT_LEFT, &TextSize);
			RenderPos.x += TextSize.cx;

			g_pRenderText->SetTextColor(GetShopText2Color(pCharacter));
			g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, c->szShopTitle, RenderBoxSize.cx - TextSize.cx, iLineHeight, RT3_SORT_LEFT, &TextSize);
			g_pRenderText->SetFont(g_hFont);

			RenderPos.x = x;
			RenderPos.y += iLineHeight;
		}
		else if (::IsStrifeMap(gMapManager->currentMap) && Hero->m_byGensInfluence != pCharacter->m_byGensInfluence && !::IsGMCharacter())
		{
			if (!pCharacter->m_nContributionPoint)
				return;

			if (KIND_PLAYER == pCharacter->GetKind() && MODEL_PLAYER == pCharacter->Object.Type)
			{
				int _TempX = (int)(c->x + c->Width * 0.5f + 20.0f);

				if (pCharacter->m_byGensInfluence == 1 || pCharacter->m_byGensInfluence == 2)
				{
					if (g_pOption == NULL || g_pOption->IsRankInfoEnabled()) g_pNewUIGensRanking->RanderMark(_TempX / g_fScreenRate_x, y / g_fScreenRate_y, pCharacter->m_byGensInfluence, pCharacter->m_byRankIndex, SEASON3B::CNewUIGensRanking::MARK_BOOLEAN, (float)RenderPos.y / g_fScreenRate_y);
				}
			}
		}

		bool bGmMode = false;

		if (g_isCharacterBuff((&pCharacter->Object), eBuff_GMEffect) || (pCharacter->CtlCode == CTLCODE_20OPERATOR) || (pCharacter->CtlCode == CTLCODE_08OPERATOR))
		{
			bGmMode = true;
			g_pRenderText->SetBgColor(30, 30, 30, 200);
			g_pRenderText->SetTextColor(200, 255, 255, 255);
		}

		if (pCharacter == Hero)
		{
			g_pRenderText->SetBgColor(60, 100, 0, 150);
			g_pRenderText->SetTextColor(200, 255, 0, 255);
		}
		else if (pCharacter->GuildMarkIndex == Hero->GuildMarkIndex)
		{
			g_pRenderText->SetBgColor(GetGuildRelationShipBGColor(GR_UNION));
			g_pRenderText->SetTextColor(GetGuildRelationShipTextColor(GR_UNION));
		}
		else
		{
			g_pRenderText->SetBgColor(GetGuildRelationShipBGColor(pCharacter->GuildRelationShip));
			g_pRenderText->SetTextColor(GetGuildRelationShipTextColor(pCharacter->GuildRelationShip));
		}

		const int nameY = playerBarY - gap - iLineHeight;
		const int nameSort = alignPlayer ? RT3_WRITE_CENTER : RT3_SORT_LEFT;
		const int nameWidth = alignPlayer ? 0 : RenderBoxSize.cx;
		int identityTop = y;
		if (alignPlayer)
		{
			RenderPos.x = playerBarX;
			const int labels = (c->Union[0] ? 1 : 0) + (c->Guild[0] ? 1 : 0);
			RenderPos.y = nameY - labels * iLineHeight;
			identityTop = RenderPos.y;
			g_pRenderText->SetFont(g_hFont);
			g_pRenderText->SetBgColor(0);
			g_pRenderText->SetTextColor(255, 225, 160, 255);
		}
		if (c->Union && c->Union[0])
		{
			g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, c->Union, nameWidth, iLineHeight, nameSort);
			RenderPos.y += iLineHeight;
		}
		if (c->Guild[0] && alignPlayer && ClassicGuildPlayer(pCharacter))
		{
			RenderLook2GuildLine(pCharacter, c->Guild, RenderPos.x, RenderPos.y, iLineHeight);
			RenderPos.y += iLineHeight;
		}
		else if (c->Guild && c->Guild[0])
		{
			const bool sameGuild = IsOtherGuildMember(pCharacter);
			const bool illustratedGuild = alignPlayer && UsesIllustratedPlayerHeadStatus();
			if (illustratedGuild)
			{
				g_pRenderText->SetFont(GetIllustratedGuildFont());
				g_pRenderText->SetTextColor(sameGuild ? GuildMateLabelColor : RGBA(255, 222, 90, 255));
			}
			else if (sameGuild)
			{
			g_pRenderText->SetTextColor(GuildMateLabelColor);
			}
			g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, c->Guild, nameWidth, iLineHeight, nameSort);
			if (illustratedGuild)
				g_pRenderText->SetFont(g_hFont);
			RenderPos.y += iLineHeight;
		}

		if (bGmMode)
		{
			g_pRenderText->SetTextColor(100, 250, 250, 255);
		}
		else
		{
			SetPlayerColor(c->Color);
		}

		if (pCharacter->GetKind() == KIND_MONSTER)
		{
			g_pRenderText->SetBgColor(0, 0, 0, 0);
			g_pRenderText->SetTextColor(GetMonsterDifficultyNameColor(pCharacter));
			g_pRenderText->SetFont(g_hMonsterFont);
			// Dois pixels visuais acima da barra para manter nome e nivel unidos ao HP.
			RenderPos.x = monsterNameCenterX;
			RenderPos.y = monsterBarY - iLineHeight + 4;
		}

		char monsterDisplayName[128];
		const char* displayName = c->ID;
		const ThinTextOutline npcOutline(pCharacter->GetKind() == KIND_NPC);
		if (pCharacter->GetKind() == KIND_MONSTER)
		{
			sprintf_s(monsterDisplayName, sizeof(monsterDisplayName), "%s Lv.%d", c->ID, pCharacter->MonsterLevel);
			displayName = monsterDisplayName;

			// A largura continua sendo a da barra de HP. Nomes longos ficam
			// centralizados e limitados ao mesmo espaco visual da barra.
		}

		if (c->x <= MouseX && MouseX < (int)(c->x + c->Width * gwinhandle->GetScreenX() / WindowWidth) &&
			c->y <= MouseY && MouseY < (int)(c->y + c->Height * gwinhandle->GetScreenY() / WindowHeight) &&
			InputEnable && Hero->SafeZone && strcmp(c->ID, Hero->ID) != NULL && (DWORD)WorldTime % 24 < 12)
		{
			unsigned int Temp = g_pRenderText->GetBgColor();
			g_pRenderText->SetBgColor(g_pRenderText->GetTextColor());
			g_pRenderText->SetTextColor(Temp);
		}

#if MAIN_UPDATE <= 303
		if (pCharacter->GetKind() == KIND_PLAYER)
		{
			int iSelectedCharacter = gmCharacters->GetCharacterIndex(pCharacter);

			if (SelectedCharacter != -1 && iSelectedCharacter == SelectedCharacter)
			{
				g_pBuffWindow->RenderBuffStatus(c->x + (c->Width / 2.f) / g_fScreenRate_x, c->y / g_fScreenRate_y, &pCharacter->Object);
			}
		}
#endif
		if (bGmMode)
		{
			g_pRenderText->SetFont(g_hFontBold);

			if (alignPlayer)
			{
				RenderPlayerHeadName(RenderPos.x, RenderPos.y, displayName, iLineHeight, bGmMode, pCharacter);
			}
			else if (npcOutline.Active())
			{
				RenderClassicNpcName(pCharacter, RenderPos.x + RenderBoxSize.cx / 2, RenderPos.y, displayName, iLineHeight);
			}
			else if (GMProtect->IsRenderWave(displayName))
			{
				g_pRenderText->RenderWave(RenderPos.x, RenderPos.y, displayName, nameWidth, iLineHeight, nameSort, NULL, strlen(displayName), false);
			}
			else
			{
				g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, displayName, nameWidth, iLineHeight, nameSort);
			}

			RenderPos.y += iLineHeight;
			g_pRenderText->SetFont(g_hFont);
		}
		else
		{
			if (pCharacter->GetKind() == KIND_MONSTER)
			{
				// Renderizado junto da barra em ZzzInterface.cpp.
			}
			else if (alignPlayer)
			{
				RenderPlayerHeadName(RenderPos.x, RenderPos.y, displayName, iLineHeight, bGmMode, pCharacter);
			}
			else if (npcOutline.Active())
			{
				RenderClassicNpcName(pCharacter, RenderPos.x + RenderBoxSize.cx / 2, RenderPos.y, displayName, iLineHeight);
			}
			else if (GMProtect->IsRenderWave(displayName))
			{
				g_pRenderText->RenderWave(RenderPos.x, RenderPos.y, displayName, nameWidth, iLineHeight, nameSort, NULL, strlen(displayName), false);
			}
			else
			{
				g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, displayName, nameWidth, iLineHeight, nameSort);
			}
			RenderPos.y += iLineHeight;
		}
		if (pCharacter->GetKind() == KIND_MONSTER)
		{
			g_pRenderText->SetFont(g_hFont);
		}

		if (c->GuildColor == 0)
			g_pRenderText->SetBgColor(10, 30, 50, 150);
		else if (c->GuildColor == 1)
			g_pRenderText->SetBgColor(30, 50, 0, 150);
		else if (bGmMode)
			g_pRenderText->SetBgColor(30, 30, 30, 200);
		else
			g_pRenderText->SetBgColor(50, 0, 0, 150);

		DWORD dwTextColor[2];
		BYTE byAlpha[2] = { 255, 255 };
		if ((c->LifeTime[0] > 0 && c->LifeTime[0] < 10))
			byAlpha[0] = 128;
		if ((c->LifeTime[1] > 0 && c->LifeTime[1] < 10))
			byAlpha[1] = 128;

		if (bGmMode)
		{
			dwTextColor[0] = RGBA(250, 200, 50, byAlpha[0]);
			dwTextColor[1] = RGBA(250, 200, 50, byAlpha[1]);
		}
		else
		{
			dwTextColor[0] = RGBA(230, 220, 200, byAlpha[0]);
			dwTextColor[1] = RGBA(230, 220, 200, byAlpha[1]);
		}

		if (alignPlayer)
		{
			RenderPos.x = playerBarX - RenderBoxSize.cx / 2;
			RenderPos.y = identityTop - iLineHeight * (c->LifeTime[1] > 0 ? 2 : 1) - gap;
		}
		if (c->LifeTime[1] > 0)
		{
			g_pRenderText->SetTextColor(dwTextColor[1]);
			g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, c->Text[1], RenderBoxSize.cx, iLineHeight, RT3_SORT_LEFT);
			RenderPos.y += iLineHeight;

			g_pRenderText->SetTextColor(dwTextColor[0]);
			g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, c->Text[0], RenderBoxSize.cx, iLineHeight);
		}
		else if (c->LifeTime[0] > 0)
		{
			g_pRenderText->SetTextColor(dwTextColor[0]);
			g_pRenderText->RenderTextClipped(RenderPos.x, RenderPos.y, c->Text[0], RenderBoxSize.cx, iLineHeight);
		}

		if (pCharacter->GetKind() == KIND_PLAYER && MODEL_PLAYER == pCharacter->Object.Type)
		{
			const int nGensMarkHeight = 18;
			int nGensMarkPosY = (RenderPos.y - y - nGensMarkHeight) / 2 + y;

			x /= g_fScreenRate_x;
			if (gmProtect->RenderGuildLogo != 0 && (g_pOption == NULL || g_pOption->IsGuildLogoNameEnabled()))
			{
				if (pCharacter->GuildStatus != G_NONE && pCharacter->GuildMarkIndex != -1)
				{
					if (alignPlayer)
						RenderAlignedGuildMark(c, playerBarX, nameY, identityTop, iLineHeight);
					else
					{
						x -= 20.f;
						CreateGuildMark(pCharacter->GuildMarkIndex, true);
						RenderBitmap(BITMAP_GUILD, (float)x, (float)y / g_fScreenRate_y, 18.f, 18.f, 0.0, 0.0, 1.f, 1.f);
					}
				}
			}

			if (c->LifeTime[1] > 0)
			{
				RenderPos.y -= iLineHeight;
			}

			if (pCharacter->m_byGensInfluence == 1 || pCharacter->m_byGensInfluence == 2)
			{
				if (g_pOption == NULL || g_pOption->IsRankInfoEnabled()) g_pNewUIGensRanking->RanderMark(x, y / g_fScreenRate_y, pCharacter->m_byGensInfluence, pCharacter->m_byRankIndex, SEASON3B::CNewUIGensRanking::MARK_BOOLEAN, (float)RenderPos.y / g_fScreenRate_y);
			}
		}
	}
}

void CGMHeadChat::MoveChat()
{
	for (int i = 0; i < MAX_CHAT; i++)
	{
		CHAT* c = &Chat[i];

		if (c->IDLifeTime > 0)
			c->IDLifeTime -= FPS_ANIMATION_FACTOR;

		if (c->LifeTime[0] > 0)
			c->LifeTime[0] -= FPS_ANIMATION_FACTOR;

		if (c->LifeTime[1] > 0)
			c->LifeTime[1] -= FPS_ANIMATION_FACTOR;

		CHARACTER* pCharacter = c->Owner;

		if (pCharacter != NULL && (!pCharacter->Object.Live || !pCharacter->Object.Visible))
		{
			c->IDLifeTime = 0;
			c->LifeTime[0] = 0;
			c->LifeTime[1] = 0;
		}

		if (c->LifeTime[0] > 0)
		{
			DisableShopTitleDraw(c->Owner);
		}

		if (pCharacter != NULL)
		{
			if (c->LifeTime[0] <= 0)
			{
				EnableShopTitleDraw(c->Owner);
			}
		}
	}
}

void CGMHeadChat::SetPlayerColor(BYTE PK)
{
	switch (PK)
	{
	case 0:
		g_pRenderText->SetTextColor(150, 255, 240, 255);
		break;//npc
	case 1:
		g_pRenderText->SetTextColor(100, 120, 255, 255);
		break;
	case 2:
		g_pRenderText->SetTextColor(140, 180, 255, 255);
		break;
	case 3:
		g_pRenderText->SetTextColor(200, 220, 255, 255);
		break;//normal
	case 4:
		g_pRenderText->SetTextColor(255, 150, 60, 255);
		break; //pk1
	case 5:
		g_pRenderText->SetTextColor(255, 80, 30, 255);
		break;  //pk2
	default:
		g_pRenderText->SetTextColor(255, 0, 0, 255);
		break;    //pk3
	}
}

bool CGMHeadChat::EnableView(CHAT* c)
{
	if (c->Owner != NULL)
	{
		return true;
	}
	return false;
}
