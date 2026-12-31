#include "stdafx.h"
#include "NewUIBossRanking.h"
#include "CGMProtect.h"
#include "MultiLanguage.h"
#include "UIControls.h"
#include "CGMFrame.h"

extern char* getMonsterName(int type);
using namespace SEASON3B;

CNewUIBossRanking* SEASON3B::g_pBossRanking = NULL;

namespace
{
	const float PanelWidth = 191.f;
	const float HeaderHeight = 52.f;
	const float RowHeight = 17.f;
	const DWORD DisplayTime = 6000;

	const char* Text(const char* english, const char* portuguese, const char* spanish)
	{
		const BYTE lang = g_pMultiLanguage ? g_pMultiLanguage->GetLanguage() : 0;
		return lang == 1 ? portuguese : lang == 2 ? spanish : english;
	}
}

CNewUIBossRanking::CNewUIBossRanking()
	: m_bEnabled(GetPrivateProfileIntA("Interface", "BossDamageRanking", gmProtect->BossRankingEnable, ".\\config.ini") != 0),
	m_bActive(false), m_byMonsterClass(0), m_byCount(0), m_Entries(), m_dwShowUntil(0),
	m_PosX(0.f), m_PosY(0.f), m_bPosInitialized(false), m_bDragging(false), m_DragOffsetX(0.f), m_DragOffsetY(0.f)
{
}

CNewUIBossRanking::~CNewUIBossRanking() = default;

void CNewUIBossRanking::ReceiveRanking(WORD monsterClass, BYTE count, const BOSS_RANKING_ENTRY* entries)
{
	if (!m_bEnabled || !entries || !count || count > MAX_BOSS_RANKING)
		return;

	m_byMonsterClass = monsterClass;
	m_byCount = count;
	for (int i = 0; i < count; ++i)
		m_Entries[i] = entries[i];

	m_bActive = true;
	m_dwShowUntil = timeGetTime() + DisplayTime;
	if (!m_bPosInitialized)
	{
		m_PosX = GetWindowsX - PanelWidth - 12.f;
		m_PosY = 49.f;
		m_bPosInitialized = true;
	}
}

bool CNewUIBossRanking::UpdateMouseEvent()
{
	if (!m_bActive)
		return false;
	if (static_cast<LONG>(m_dwShowUntil - timeGetTime()) <= 0 && !m_bDragging)
	{
		m_bActive = false;
		return false;
	}

	const float panelHeight = HeaderHeight + m_byCount * RowHeight + 7.f;
	const float maxX = (std::max)(0.f, GetWindowsX - PanelWidth);
	const float maxY = (std::max)(0.f, GetWindowsY - panelHeight);
	m_PosX = (std::max)(0.f, (std::min)(m_PosX, maxX));
	m_PosY = (std::max)(0.f, (std::min)(m_PosY, maxY));
	if (SEASON3B::IsPress(VK_LBUTTON) && SEASON3B::CheckMouseIn(m_PosX, m_PosY, PanelWidth, 23.f))
	{
		m_bDragging = true;
		m_DragOffsetX = MouseX - m_PosX;
		m_DragOffsetY = MouseY - m_PosY;
	}
	if (m_bDragging && MouseLButton)
	{
		m_PosX = (std::max)(0.f, (std::min)(MouseX - m_DragOffsetX, maxX));
		m_PosY = (std::max)(0.f, (std::min)(MouseY - m_DragOffsetY, maxY));
		return true;
	}
	m_bDragging = false;
	return SEASON3B::CheckMouseIn(m_PosX, m_PosY, PanelWidth, panelHeight);
}

void CNewUIBossRanking::Render()
{
	if (!m_bActive)
		return;

	EnableAlphaTest(true);
	glColor4f(1.f, 1.f, 1.f, 1.f);
	const float x = m_PosX, y = m_PosY;
	SEASON3B::window_backmsg(x, y, PanelWidth, HeaderHeight + m_byCount * RowHeight + 7.f);
	g_pRenderText->SetFont(g_hFontBold);
	g_pRenderText->SetBgColor(0);
	g_pRenderText->SetTextColor(CLRDW_GOLD);
	g_pRenderText->RenderFont(x, y + 3.f, Text("Damage ranking", "Ranking de dano", "Ranking de dano"), PanelWidth, 15, RT3_SORT_CENTER);
	const char* name = getMonsterName(m_byMonsterClass);
	if (!name || !name[0])
		name = Text("Boss", "Chefe", "Jefe");
	g_pRenderText->SetTextColor(CLRDW_WHITE);
	g_pRenderText->RenderFont(x, y + 21.f, name, PanelWidth, 15, RT3_SORT_CENTER);

	g_pRenderText->SetTextColor(CLRDW_GOLD);
	g_pRenderText->RenderFont(x + 24.f, y + 38.f, Text("Player", "Jogador", "Jugador"), 78, 14, RT3_SORT_LEFT);
	g_pRenderText->RenderFont(x + 111.f, y + 38.f, Text("Damage", "Dano", "Dano"), 68, 14, RT3_SORT_RIGHT);
	for (int i = 0; i < m_byCount; ++i)
	{
		const float rowY = y + HeaderHeight + i * RowHeight;
		char rank[5], player[11] = {}, damage[32];
		sprintf_s(rank, "%d", i + 1);
		memcpy(player, m_Entries[i].Name, sizeof(m_Entries[i].Name));
		const DWORD amount = m_Entries[i].Damage;
		if (amount >= 1000000000)
			sprintf_s(damage, "%lu.%03lu.%03lu.%03lu", amount / 1000000000, amount / 1000000 % 1000, amount / 1000 % 1000, amount % 1000);
		else if (amount >= 1000000)
			sprintf_s(damage, "%lu.%03lu.%03lu", amount / 1000000, amount / 1000 % 1000, amount % 1000);
		else if (amount >= 1000)
			sprintf_s(damage, "%lu.%03lu", amount / 1000, amount % 1000);
		else
			sprintf_s(damage, "%lu", amount);
		g_pRenderText->SetTextColor(i == 0 ? CLRDW_GOLD : CLRDW_WHITE);
		g_pRenderText->RenderFont(x + 8.f, rowY, rank, 14, 15, RT3_SORT_CENTER);
		g_pRenderText->RenderFont(x + 24.f, rowY, player, 83, 15, RT3_SORT_LEFT);
		g_pRenderText->RenderFont(x + 111.f, rowY, damage, 68, 15, RT3_SORT_RIGHT);
	}
	DisableAlphaBlend();
}
