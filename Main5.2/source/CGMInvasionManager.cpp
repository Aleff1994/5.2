#include "stdafx.h"
#include "jpexs.h"
#include "UIBaseDef.h"
#include "UIControls.h"
#include "CGMInvasionManager.h"
#include "CBInterface.h"
#include "NewUISystem.h"
#include "ZzzCharacter.h"
#include "ZzzAI.h"
#include "MultiLanguage.h"
#include "MapManager.h"

extern int FontHeight;
extern char* getMonsterName(int type);
extern bool CharacterAnimation(CHARACTER* c, OBJECT* o);

// HUD coordinates here are physical pixels. Pick a font that fits the slot
// before drawing, leaving a pixel on each side for the edge of the letters.
static HFONT HudLabelFont(int size)
{
	static HFONT fonts[6] = {};
	HFONT& font = fonts[size - 10];
	if (!font)
		font = CreateFontA(-size, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
	return font ? font : g_hFontBold;
}

namespace
{
	const float MapPanelWidth = 260.f, MapPanelHeight = 190.f, ZoneMapSize = 150.f;
	const int IMAGE_INVASION_MAP_ATLAS = BITMAP_MINI_MAP_BEGIN + 9;

	void ZoneFill(float x, float y, float w, float h, BYTE r, BYTE g, BYTE b)
	{
		EnableAlphaTest(false);
		glColor4ub(r, g, b, 255);
		RenderColor(x, y, w, h);
		EndRenderColor();
	}

	void ZoneText(float x, float y, const char* value, float width, DWORD color)
	{
		g_pRenderText->SetFont(g_hFontBold);
		g_pRenderText->SetBgColor(0);
		g_pRenderText->SetTextColor(color);
		g_pRenderText->RenderFont(x, y, value, width, 16, width ? RT3_SORT_CENTER : RT3_SORT_LEFT);
	}

	const char* GetInvasionText(const char* english, const char* portuguese, const char* spanish)
	{
		if (g_pMultiLanguage == NULL)
			return english;

		switch (g_pMultiLanguage->GetLanguage())
		{
		case 1: return portuguese;
		case 2: return spanish;
		default: return english;
		}
	}

	const char* GetInvasionMonsterName(int monsterIndex)
	{
		const char* name = getMonsterName(monsterIndex);
		if (name != NULL && name[0] != '\0')
			return name;

		// O ID 42 (Red Dragon) nao existe nas tabelas NpcName originais desta base.
		if (monsterIndex == 42)
			return "Red Dragon";

		return GetInvasionText("Unknown monster", "Monstro desconhecido", "Monstruo desconocido");
	}
}

SEASON3B::CGMInvasionManager::CGMInvasionManager()
{
	m_CountActive = 0;
	is_Opentable = false;
	currentInvasion = -1;
	last_time = std::chrono::steady_clock::now();

	m_Pos.x = 0;
	m_Pos.y = 0;
	m_RenderFrameX = 0;
	m_RenderFrameY = 0;
	m_BossPreview = NULL;
	m_BossPreviewIndex = -1;
	m_BossPreviewRenderScale = 0.35f;
	m_BossPreviewCenterY = 0.0f;
	m_BossPreviewCenterZ = 0.0f;
	m_BossPreviewMeasuredSize = 0.0f;

	InvasionInfo.clear();
}

SEASON3B::CGMInvasionManager::~CGMInvasionManager()
{
	for (type_map_invasion::iterator it = InvasionInfo.begin(); it != InvasionInfo.end(); ++it)
	{
		it->second.total_monster.clear();
	}

	InvasionInfo.clear();
}

void SEASON3B::CGMInvasionManager::SetInvasion(int Index, DWORD TimeRemaing, char* Name)
{
	if (Index != -1 && Index >= 0 && Index < MAX_INVASION)
	{
		if (TimeRemaing > 0 && currentInvasion == -1)
		{
			currentInvasion = Index;
			m_SelectedZone = 0;
		}
		INVASION_GLOBAL_INFO& invasion = InvasionInfo[Index];

		// Asignar la nueva información
		invasion.index = Index;
		invasion.Name = Name; // Si 'Name' es un char*, usa std::string para asignar directamente
		invasion.TimeRemaing = TimeRemaing;
		// Limpiar los monstruos previos si los hubiera
		invasion.total_monster.clear();
		if (TimeRemaing == 0)
		{
			invasion.zones.clear();
			if (currentInvasion == Index)
			{
				currentInvasion = -1;
				for (const auto& entry : InvasionInfo)
					if (entry.second.TimeRemaing > 0) { currentInvasion = entry.first; break; }
				m_SelectedZone = 0;
			}
		}
		m_CountActive = static_cast<int>(std::count_if(InvasionInfo.begin(), InvasionInfo.end(),
			[](const type_map_invasion::value_type& entry) { return entry.second.TimeRemaing > 0; }));
	}
}

void SEASON3B::CGMInvasionManager::SetMonsterKill(int Index, int MonsterIndex, int Monster_Kill, int MonsterCount)
{
	if (Index != -1 && Index >= 0 && Index < MAX_INVASION)
	{
		INVASION_GLOBAL_INFO* invasion = FindInvasion(Index);

		if (invasion != NULL)
		{
			size_t length = invasion->total_monster.size();

			for (size_t i = 0; i < length; i++)
			{
				INVASION_MONSTER_INFO* info = &invasion->total_monster[i];

				if (info->MonsterIndex == MonsterIndex)
				{
					info->Monster_Kill = Monster_Kill;

					info->MonsterCount = MonsterCount;
				}
			}
		}
	}
}

void SEASON3B::CGMInvasionManager::SetMonsterCount(int Index, int MonsterIndex, int Monster_Kill, int MonsterCount)
{
	if (Index != -1 && Index >= 0 && Index < MAX_INVASION)
	{
		INVASION_GLOBAL_INFO* invasion = FindInvasion(Index);

		if (invasion != NULL)
		{
			invasion->total_monster.push_back({ MonsterIndex, Monster_Kill, MonsterCount });
		}
	}
}

void SEASON3B::CGMInvasionManager::Update()
{
	auto current_time = std::chrono::steady_clock::now();
	double difTime = std::chrono::duration<double>(current_time - last_time).count();

	if (difTime >= 1.0)
	{
		m_CountActive = 0;
		last_time = current_time;

		for (type_map_invasion::iterator it = InvasionInfo.begin(); it != InvasionInfo.end(); ++it)
		{
			INVASION_GLOBAL_INFO* invasion = &it->second;

			if (invasion->TimeRemaing > 0)
			{
				m_CountActive++;
				invasion->TimeRemaing -= 1;

				if (currentInvasion == -1)
				{
					currentInvasion = it->first;
				}
			}
			else
			{
				if (currentInvasion == it->first)
				{
					currentInvasion = -1;
				}
			}
		}
	}
}

void SEASON3B::CGMInvasionManager::SetPos(float RenderFrameX, float RenderFrameY)
{
	float RenderSizeX = 160.0;

	m_RenderFrameX = RenderFrameX;

	m_RenderFrameY = RenderFrameY;

	m_RenderFrameX -= (RenderSizeX / 2.f);
}

bool SEASON3B::CGMInvasionManager::UpdateMouseEvent()
{
	float RenderSizeX = 160.0;
	float RenderSizeY = 160.0;

	RenderSizeY = ((FontHeight + 2) * 2) / g_fScreenRate_y;

	if ((m_RenderFrameX + RenderSizeX) > GetScreenWidth()
		|| g_pNewUISystem->IsVisible(INTERFACE_MINI_MAP)
		|| g_pNewUISystem->IsVisible(INTERFACE_INGAMESHOP)
		|| g_pNewUISystem->IsVisible(INTERFACE_MASTER_LEVEL)
		)
	{
		return false;
	}

	if (SEASON3B::CheckMouseIn(m_RenderFrameX, m_RenderFrameY, RenderSizeX, RenderSizeY))
	{
		if (SEASON3B::IsRelease(VK_LBUTTON))
		{
			if (m_CountActive > 0 && SEASON3B::CheckMouseIn(m_RenderFrameX + 3.0, m_RenderFrameY + (RenderSizeY - 18.f) / 2.f, 17.f, 18.f))
			{
				this->PreviousInvasion();
			}
			else if (m_CountActive > 0 && SEASON3B::CheckMouseIn(m_RenderFrameX + RenderSizeX - 20.0, m_RenderFrameY + (RenderSizeY - 18.f) / 2.f, 17.f, 18.f))
			{
				this->NextInvasion();
			}
			else
			{
				is_Opentable = !is_Opentable;
			}
		}
		return true;
	}

	return false;
}

void SEASON3B::CGMInvasionManager::RenderFrame(float RenderFrameX, float RenderFrameY)
{
	float RenderSizeX = 160.0;
	float RenderSizeY = 160.0;
	float _ScreenX = 0.f, _ScreenY = 0.f;

	if ((m_RenderFrameX + RenderSizeX) > GetScreenWidth()
		|| g_pNewUISystem->IsVisible(INTERFACE_MINI_MAP)
		|| g_pNewUISystem->IsVisible(INTERFACE_INGAMESHOP)
		|| g_pNewUISystem->IsVisible(INTERFACE_MASTER_LEVEL)
		)
	{
		if (GetTickCount() - m_LastAgendaPreview > 250) ClearBossPreview();
		return;
	}

	if (m_CountActive > 0)
	{
		INVASION_GLOBAL_INFO* Invasion = this->FindInvasion(currentInvasion);
		const INVASION_MONSTER_INFO* hoveredBoss = NULL;
		float hoveredBossY = 0.0f;

		_ScreenX = (m_RenderFrameX * g_fScreenRate_x);
		_ScreenY = (m_RenderFrameY * g_fScreenRate_y);

		RenderSizeY = ((FontHeight + 2) * 2);

		SEASON3B::RenderImageF(IMAGE_INVASION_SELECTOR, m_RenderFrameX, m_RenderFrameY, RenderSizeX, RenderSizeY / g_fScreenRate_y, 0.0, 0.0, 512.0, 96.0);

		const HFONT savedFont = g_pRenderText->GetFont();
		const DWORD savedColor = g_pRenderText->GetTextColor();
		const DWORD savedBg = g_pRenderText->GetBgColor();
		const char* title = Invasion && !Invasion->Name.empty() ? Invasion->Name.c_str() :
			GetInvasionText("Invasion", "Invasao", "Invasion");
		const int inset = static_cast<int>(21.f * g_fScreenRate_x + .5f);
		const int available = (std::max)(1, static_cast<int>(RenderSizeX * g_fScreenRate_x) - inset * 2);
		const int preferred = (std::max)(12, (std::min)(15, static_cast<int>(RenderSizeY * .62f)));
		for (int size = preferred; size >= 10; --size)
		{
			g_pRenderText->SetFont(HudLabelFont(size));
			SIZE extent = {};
			g_pMultiLanguage->_GetTextExtentPoint32(g_pRenderText->GetFontDC(), title, lstrlen(title), &extent);
			if (extent.cx + 2 <= available && extent.cy + 2 <= RenderSizeY) break;
		}
		g_pRenderText->SetBgColor(0);
		g_pRenderText->SetTextColor(255, 221, 115, 255);
		g_pRenderText->RenderTextClipped(_ScreenX + inset, _ScreenY, title, available, RenderSizeY, RT3_SORT_CENTER);
		g_pRenderText->SetFont(savedFont);
		g_pRenderText->SetTextColor(savedColor);
		g_pRenderText->SetBgColor(savedBg);

		if (m_CountActive > 0)
		{
			RenderlookFetch(IMAGE_ND_BTN_L, m_RenderFrameX + 3.0, m_RenderFrameY + (RenderSizeY / g_fScreenRate_y - 18.f) / 2.f, true);

			RenderlookFetch(IMAGE_ND_BTN_R, m_RenderFrameX + RenderSizeX - 20.0, m_RenderFrameY + (RenderSizeY / g_fScreenRate_y - 18.f) / 2.f, true);
		}

		if (is_Opentable)
		{
			if (Invasion && Invasion->TimeRemaing > 0)
			{
				char pszText[100];
				size_t length = Invasion->total_monster.size();

				int totalseconds = Invasion->TimeRemaing;
				int hours = totalseconds / 3600;
				int minutes = (totalseconds / 60) % 60;
				int seconds = totalseconds % 60;

				sprintf_s(pszText, "%s: %02d:%02d:%02d",
					GetInvasionText("Time", "Tempo", "Tiempo"), hours, minutes, seconds);

				_ScreenY = RenderSizeY + 8 * g_fScreenRate_y;

				length += 2;
				RenderSizeY = ((FontHeight + 3) * length);
				length -= 2;

				SEASON3B::RenderImageF(IMAGE_INVASION_DETAILS, m_RenderFrameX, _ScreenY / g_fScreenRate_y, RenderSizeX, RenderSizeY / g_fScreenRate_y, 0.0, 0.0, 512.0, 320.0);

				RenderSizeY = (FontHeight * 2);

				g_pRenderText->SetTextColor(CLRDW_GOLD);
				g_pRenderText->RenderTextClipped(_ScreenX, _ScreenY, pszText, (RenderSizeX * g_fScreenRate_x), RenderSizeY, RT3_SORT_CENTER);

				_ScreenY += RenderSizeY;

				g_pRenderText->SetFont(g_hFont);

				g_pRenderText->SetTextColor(CLRDW_WHITE3);

				RenderSizeY = (FontHeight + 2);

				_ScreenX += 6 * g_fScreenRate_x;

				for (size_t i = 0; i < length; i++)
				{
					INVASION_MONSTER_INFO* Data = &Invasion->total_monster[i];
					const float rowX = _ScreenX / g_fScreenRate_x;
					const float rowY = _ScreenY / g_fScreenRate_y;
					const float rowHeight = RenderSizeY / g_fScreenRate_y;

					if (SEASON3B::CheckMouseIn(rowX, rowY, RenderSizeX - 12.0f, rowHeight))
					{
						hoveredBoss = Data;
						hoveredBossY = rowY;
					}

					sprintf_s(pszText, "- %s (%d / %d)", GetInvasionMonsterName(Data->MonsterIndex), Data->Monster_Kill, Data->MonsterCount);

					g_pRenderText->RenderTextClipped(_ScreenX, _ScreenY, pszText, 0, RenderSizeY, RT3_SORT_LEFT);
					_ScreenY += RenderSizeY;
				}
			}
		}

		if (hoveredBoss != NULL)
			RenderBossHover(hoveredBoss, hoveredBossY);
		else
			if (GetTickCount() - m_LastAgendaPreview > 250) ClearBossPreview();
	}
	else
	{
		if (GetTickCount() - m_LastAgendaPreview > 250) ClearBossPreview();
	}
}

void SEASON3B::CGMInvasionManager::RenderBossHover(const INVASION_MONSTER_INFO* selectedBoss, float anchorY)
{
	if (selectedBoss == NULL)
	{
		ClearBossPreview();
		return;
	}

	if (!EnsureBossPreview(selectedBoss->MonsterIndex))
		return;

	const float panelWidth = 154.0f;
	const float panelHeight = 170.0f;
	float panelX = m_RenderFrameX + 166.0f;
	if (panelX + panelWidth > GetWindowsX)
		panelX = m_RenderFrameX - panelWidth - 6.0f;
	panelX = max(2.0f, panelX);
	float panelY = max(2.0f, anchorY - 22.0f);
	if (panelY + panelHeight > GetWindowsY)
		panelY = max(2.0f, GetWindowsY - panelHeight - 2.0f);

	const float screenX = panelX * g_fScreenRate_x;
	const float screenY = panelY * g_fScreenRate_y;

	jpexs::RenderBoxjpexs_dds(IMAGE_HUD_PLAYER, screenX, screenY,
		panelWidth * g_fScreenRate_x, panelHeight);

	g_pRenderText->SetBgColor(0);
	g_pRenderText->SetFont(g_hFontBold);
	g_pRenderText->SetTextColor(CLRDW_GOLD);
	g_pRenderText->RenderTextClipped(screenX, screenY + 2.0f,
		GetInvasionMonsterName(selectedBoss->MonsterIndex), panelWidth * g_fScreenRate_x,
		FontHeight + 2, RT3_SORT_CENTER);

	RenderBossPreview3D(panelX + 5.0f, panelY + 19.0f,
		panelWidth - 10.0f, panelHeight - 48.0f);

	char bossText[128];
	sprintf_s(bossText, "%s: %d / %d",
		GetInvasionText("Defeated", "Eliminados", "Eliminados"),
		selectedBoss->Monster_Kill, selectedBoss->MonsterCount);
	g_pRenderText->SetFont(g_hFontBold);
	g_pRenderText->SetTextColor(CLRDW_YELLOW);
	g_pRenderText->RenderTextClipped(screenX + 4.0f * g_fScreenRate_x,
		screenY + panelHeight - FontHeight - 5.0f, bossText,
		(panelWidth - 8.0f) * g_fScreenRate_x, FontHeight + 2, RT3_SORT_CENTER);
}

void SEASON3B::CGMInvasionManager::ClearBossPreview()
{
	if (m_BossPreview != NULL && m_BossPreview->Object.Live)
		DeleteCharacter(m_BossPreview, &m_BossPreview->Object);

	m_BossPreview = NULL;
	m_BossPreviewIndex = -1;
	m_BossPreviewRenderScale = 0.35f;
	m_BossPreviewCenterY = 0.0f;
	m_BossPreviewCenterZ = 0.0f;
	m_BossPreviewMeasuredSize = 0.0f;
}

bool SEASON3B::CGMInvasionManager::EnsureBossPreview(int monsterIndex)
{
	if (m_BossPreview != NULL && m_BossPreview->Object.Live &&
		m_BossPreviewIndex == monsterIndex)
		return true;

	ClearBossPreview();
	m_BossPreview = CreateMonster(monsterIndex, 0, 0, -32000);
	if (m_BossPreview == NULL)
		return false;

	m_BossPreviewIndex = monsterIndex;
	m_BossPreviewRenderScale = min(0.78f, max(0.38f, m_BossPreview->Object.Scale * 0.55f));
	m_BossPreview->Key = -32000;
	m_BossPreview->Object.Live = true;
	m_BossPreview->Object.Visible = false;
	Vector(-300.0f, -300.0f, -300.0f, m_BossPreview->Object.Position);
	Vector(0.9f, 0.9f, 0.9f, m_BossPreview->Object.Light);
	SetAction(&m_BossPreview->Object, MONSTER01_STOP1);
	m_BossPreview->Object.AnimationFrame = 0.0f;
	m_BossPreview->Object.PriorAnimationFrame = 0.0f;
	return true;
}

void SetInvasionPreviewBounds(float* minimum, float* maximum);

void SEASON3B::CGMInvasionManager::RenderBossPreview3D(float x, float y, float width, float height)
{
	if (m_BossPreview == NULL || !m_BossPreview->Object.Live)
		return;

	CHARACTER* c = m_BossPreview;
	OBJECT* o = &c->Object;
	const float oldScale = o->Scale;
	vec3_t oldAngle;
	VectorCopy(o->Angle, oldAngle);
	const bool oldHideShadow = c->HideShadow;
	const bool oldFog = FogEnable;

	BMD* model = gmClientModels->GetModel(o->Type);
	if (model == NULL)
		return;

	// O preview usa o mesmo modelo carregado pelo mapa. Nao execute a IA completa
	// do monstro aqui: ela depende do mapa atual e pode alterar o boss real.
	// Avance apenas a animacao ociosa do modelo e restaure todo estado compartilhado.
	vec3_t oldBodyOrigin;
	vec3_t oldBodyAngle;
	vec3_t oldBodyLight;
	VectorCopy(model->BodyOrigin, oldBodyOrigin);
	VectorCopy(model->BodyAngle, oldBodyAngle);
	VectorCopy(model->BodyLight, oldBodyLight);
	const float oldBodyScale = model->BodyScale;
	const WORD oldModelAction = model->CurrentAction;
	model->PlayAnimation(&o->AnimationFrame, &o->PriorAnimationFrame,
		&o->PriorAction, 0.08f, o->Position, o->Angle);
	FogEnable = false;
	const float aspect = (width * g_fScreenRate_x) / max(1.0f, height * g_fScreenRate_y);
	const bool measuring = m_BossPreviewMeasuredSize <= 1.0f;
	// At distance 10000, the 1-degree projection is about 175 units tall.
	// Leave space around the animated silhouette and attached weapons.
	m_BossPreviewRenderScale = measuring ? 0.20f : min(0.95f, 136.0f / m_BossPreviewMeasuredSize);

	const float modelCenterY = (m_BossPreviewMeasuredSize > 1.0f) ?
		m_BossPreviewCenterY * m_BossPreviewRenderScale :
		(o->BoundingBoxMin[1] + o->BoundingBoxMax[1]) * 0.5f * m_BossPreviewRenderScale;
	const float modelCenterZ = (m_BossPreviewMeasuredSize > 1.0f) ?
		m_BossPreviewCenterZ * m_BossPreviewRenderScale :
		(o->BoundingBoxMin[2] + o->BoundingBoxMax[2]) * 0.5f * m_BossPreviewRenderScale;

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glViewport2(x * g_fScreenRate_x, y * g_fScreenRate_y,
		width * g_fScreenRate_x, height * g_fScreenRate_y);
	gluPerspective2(1.0f, (width * g_fScreenRate_x) / (height * g_fScreenRate_y), 2000, 20000);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	GetOpenGLMatrix(CameraMatrix);
	EnableDepthTest();
	EnableDepthMask();
	glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
	glRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
	// O centro visual calculado acima deve coincidir com o centro do viewport.
	// Os deslocamentos fixos antigos empurravam modelos altos/assimetrico para a borda.
	glTranslatef(-10000.0f, 0.0f, 0.0f);
	glTranslatef(-o->Position[0], -(o->Position[1] + modelCenterY),
		-(o->Position[2] + modelCenterZ));

	Vector(0.0f, 0.0f, 70.0f + sinf((float)timeGetTime() * 0.0015f) * 12.0f, o->Angle);
	o->Scale = m_BossPreviewRenderScale;
	c->HideShadow = true;
	if (c->MonsterIndex == 135 && !Bitmaps.FindTexture(BITMAP_WHITE_WIZARD))
		LoadBitmap("Monster\\King11.jpg", BITMAP_WHITE_WIZARD, GL_LINEAR, GL_CLAMP_TO_EDGE);
	Vector(0.95f, 0.95f, 0.95f, o->Light);

	DisableAlphaBlend();
	EnableDepthTest();
	EnableCullFace();
	EnableDepthMask();
	glDepthFunc(GL_LEQUAL);
	glAlphaFunc(GL_GREATER, 0.25f);
	glDisable(GL_FOG);
	// Limit the depth clear to the preview so the scene keeps its depth buffer.
	glPushAttrib(GL_SCISSOR_BIT);
	glEnable(GL_SCISSOR_TEST);
	glScissor(static_cast<GLint>(x * g_fScreenRate_x),
		static_cast<GLint>(WindowHeight - (y + height) * g_fScreenRate_y),
		static_cast<GLsizei>(width * g_fScreenRate_x),
		static_cast<GLsizei>(height * g_fScreenRate_y));
	glClear(GL_DEPTH_BUFFER_BIT);

	vec3_t visualMin = { FLT_MAX, FLT_MAX, FLT_MAX };
	vec3_t visualMax = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
	if (measuring)
		SetInvasionPreviewBounds(visualMin, visualMax);
	RenderCharacter(c, o);
	if (measuring)
	{
		SetInvasionPreviewBounds(nullptr, nullptr);
		if (visualMax[1] >= visualMin[1] && visualMax[2] >= visualMin[2])
		{
			m_BossPreviewCenterY = ((visualMin[1] + visualMax[1]) * 0.5f - o->Position[1]) / o->Scale;
			m_BossPreviewCenterZ = ((visualMin[2] + visualMax[2]) * 0.5f - o->Position[2]) / o->Scale;
			const float fitHeight = max(visualMax[2] - visualMin[2], (visualMax[1] - visualMin[1]) / aspect);
			m_BossPreviewMeasuredSize = max(2.0f, fitHeight / o->Scale);
		}
	}
	glPopAttrib();

	o->Scale = oldScale;
	VectorCopy(oldAngle, o->Angle);
	c->HideShadow = oldHideShadow;
	VectorCopy(oldBodyOrigin, model->BodyOrigin);
	VectorCopy(oldBodyAngle, model->BodyAngle);
	VectorCopy(oldBodyLight, model->BodyLight);
	model->BodyScale = oldBodyScale;
	model->CurrentAction = oldModelAction;

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glViewport2(0, 0, WindowWidth, WindowHeight);
	EnableAlphaTest();
	DisableDepthTest();
	DisableDepthMask();
	DisableCullFace();
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	FogEnable = oldFog;
	if (oldFog)
		glEnable(GL_FOG);
}

void SEASON3B::CGMInvasionManager::NextInvasion()
{
	// Buscar el iterador que apunta a la clave actual
	auto it = InvasionInfo.find(currentInvasion);

LABEL_REPEAT:
	// Si no existe o ya está al final, no hay siguiente
	if (it == InvasionInfo.end() || std::next(it) == InvasionInfo.end())
	{
		return; // Retornar si no hay siguiente clave
	}

	// Avanzar al siguiente iterador
	++it;

	// Devolver la siguiente clave
	if (it->second.TimeRemaing == 0)
	{
		goto LABEL_REPEAT;
	}

	currentInvasion = it->first;
}

void SEASON3B::CGMInvasionManager::PreviousInvasion()
{
	// Buscar el iterador que apunta a la clave actual
	auto it = InvasionInfo.find(currentInvasion);

LABEL_REPEAT:
	// Si no existe o ya es el primero, no hay clave anterior
	if (it == InvasionInfo.end() || it == InvasionInfo.begin())
	{
		return; // Retornar si no hay clave anterior
	}

	// Retroceder al iterador anterior
	--it;

	if (it->second.TimeRemaing == 0)
	{
		goto LABEL_REPEAT;
	}

	currentInvasion = it->first;
}

INVASION_GLOBAL_INFO* SEASON3B::CGMInvasionManager::FindInvasion(int Index)
{
	// Buscar en el map usando find
	auto it = InvasionInfo.find(Index);

	// Verificar si se encontró el elemento
	if (it != InvasionInfo.end())
	{
		// Devolver un puntero al valor asociado (INVASION_GLOBAL_INFO)
		return &(it->second);
	}

	return NULL;
}


bool SEASON3B::CGMInvasionManager::HandleMapClick(float left, float top, const INVASION_GLOBAL_INFO& invasion)
{
	if (!SEASON3B::CheckMouseIn(left, top, MapPanelWidth, MapPanelHeight))
		return false;
	if (!SEASON3B::IsRelease(VK_LBUTTON))
		return true;

	const size_t active = m_SelectedZone < invasion.zones.size() ? m_SelectedZone : 0;
	const auto& zone = invasion.zones[active];
	const float mapLeft = left + 10.f, mapTop = top + 28.f;
	for (size_t i = 0; i < invasion.zones.size(); ++i)
	{
		const auto& pin = invasion.zones[i];
		if (pin.map != zone.map)
			continue;
		const float px = mapLeft + pin.x * ZoneMapSize / 256.f;
		const float py = mapTop + (255 - pin.y) * ZoneMapSize / 256.f;
		if (SEASON3B::CheckMouseIn(px - 7.f, py - 7.f, 14.f, 14.f))
		{
			m_SelectedZone = i;
			return true;
		}
	}

	const bool prev = SEASON3B::CheckMouseIn(left + 174.f, top + 156.f, 32.f, 20.f);
	const bool next = SEASON3B::CheckMouseIn(left + 214.f, top + 156.f, 32.f, 20.f);
	if (prev || next)
		m_SelectedZone = (active + invasion.zones.size() + (next ? 1 : -1)) % invasion.zones.size();
	return true;
}

void SEASON3B::CGMInvasionManager::RenderMapPanel(float left, float top, const INVASION_GLOBAL_INFO& invasion)
{
	const size_t active = m_SelectedZone < invasion.zones.size() ? m_SelectedZone : 0;
	const bool hasZones = !invasion.zones.empty();
	const bool isActive = invasion.TimeRemaing > 0;
	const INVASION_MAP_ZONE noZone = { static_cast<BYTE>(gMapManager->currentMap), 0, 0, 0, 0, false };
	const auto& zone = hasZones ? invasion.zones[active] : noZone;
	if (m_MapLoaded != zone.map)
	{
		if (m_MapAvailable)
			DeleteBitmap(IMAGE_INVASION_MAP_ATLAS);
		m_MapLoaded = zone.map;
		char path[96];
		sprintf_s(path, "Data\\FullMiniMap\\World%d.ozt", zone.map + 1);
		FILE* file = fopen(path, "rb");
		m_MapAvailable = file != NULL;
		if (file)
		{
			fclose(file);
			sprintf_s(path, "FullMiniMap\\World%d.tga", zone.map + 1);
			LoadBitmap(path, IMAGE_INVASION_MAP_ATLAS, GL_LINEAR);
		}
	}

	glColor4f(1.f, 1.f, 1.f, 1.f);
	ZoneFill(left, top, MapPanelWidth, MapPanelHeight, 107, 88, 59);
	ZoneFill(left + 1, top + 1, MapPanelWidth - 2, MapPanelHeight - 2, 32, 29, 23);
	ZoneFill(left + 1, top + 1, MapPanelWidth - 2, 22, 43, 36, 26);
	const float mapLeft = left + 10.f, mapTop = top + 28.f;
	if (m_MapAvailable)
	{
		glColor4f(1.f, 1.f, 1.f, 1.f);
		RenderBitmap(IMAGE_INVASION_MAP_ATLAS, mapLeft, mapTop, ZoneMapSize, ZoneMapSize);
	}
	else
	{
		ZoneFill(mapLeft, mapTop, ZoneMapSize, ZoneMapSize, 30, 31, 27);
		for (int i = 1; i < 4; ++i)
		{
			ZoneFill(mapLeft + i * ZoneMapSize / 4.f, mapTop, 1.f, ZoneMapSize, 85, 78, 61);
			ZoneFill(mapLeft, mapTop + i * ZoneMapSize / 4.f, ZoneMapSize, 1.f, 85, 78, 61);
		}
	}

	char text[96];
	int total = 0, alive = 0;
	for (const auto& pin : invasion.zones)
	{
		if (pin.map == zone.map)
		{
			total += pin.total;
			alive += pin.alive;
		}
	}

	for (size_t i = 0; i < invasion.zones.size(); ++i)
	{
		const auto& pin = invasion.zones[i];
		if (pin.map != zone.map)
			continue;
		const float px = mapLeft + pin.x * ZoneMapSize / 256.f;
		const float py = mapTop + (255 - pin.y) * ZoneMapSize / 256.f;
		if (pin.bossAlive)
		{
			const float radius = i == active ? 10.f : 9.f;
			ZoneFill(px - radius, py - radius, 2.f * radius, 2.f * radius, 233, 181, 91);
			ZoneFill(px - radius + 1.f, py - radius + 1.f, 2.f * radius - 2.f, 2.f * radius - 2.f, 118, 27, 21);
			ZoneText(px - 8.f, py - 7.f, "B", 16.f, CLRDW_GOLD);
			continue;
		}
		if (i == active)
			ZoneFill(px - 8.f, py - 8.f, 16.f, 16.f, 205, 158, 86);
		if (pin.alive)
			ZoneFill(px - 7.f, py - 7.f, 14.f, 14.f, 127, 61, 30);
		else
			ZoneFill(px - 7.f, py - 7.f, 14.f, 14.f, 44, 83, 63);
		if (pin.alive)
			sprintf_s(text, "%d", pin.alive);
		else
			strcpy_s(text, "OK");
		ZoneText(px - 8.f, py - 8.f, text, 16.f, CLRDW_WHITE);
	}

	ZoneText(left + 11.f, top + 3.f, isActive ? invasion.Name.c_str() :
		GetInvasionText("No active invasion", "Nenhuma invasao ativa", "Sin invasion activa"), 235.f, CLRDW_GOLD);
	ZoneText(left + 173.f, top + 138.f, gMapManager->GetMapName(zone.map), 78.f, CLRDW_WHITE);
	if (!isActive)
	{
		ZoneText(left + 173.f, top + 34.f, GetInvasionText("Current map", "Mapa atual", "Mapa actual"), 78.f, CLRDW_GOLD);
		ZoneText(left + 173.f, top + 59.f, GetInvasionText("No targets", "Sem alvos", "Sin objetivos"), 78.f, CLRDW_WHITE);
		return;
	}

	const DWORD seconds = invasion.TimeRemaing;
	sprintf_s(text, "%02u:%02u:%02u", seconds / 3600, seconds / 60 % 60, seconds % 60);
	ZoneText(left + 173.f, top + 29.f, text, 0, CLRDW_GOLD);
	if (!hasZones)
	{
		ZoneText(left + 173.f, top + 56.f, GetInvasionText("No map data", "Sem regioes", "Sin zonas"), 78.f, CLRDW_WHITE);
		return;
	}
	sprintf_s(text, GetInvasionText("Map: %d/%d alive", "Mapa: %d/%d vivos", "Mapa: %d/%d vivos"), alive, total);
	ZoneText(left + 173.f, top + 51.f, text, 0, CLRDW_WHITE);
	sprintf_s(text, GetInvasionText("Sector %u/%u", "Regiao %u/%u", "Zona %u/%u"),
		static_cast<unsigned>(active + 1), static_cast<unsigned>(invasion.zones.size()));
	ZoneText(left + 173.f, top + 75.f, text, 0, CLRDW_GOLD);
	sprintf_s(text, "%s %d, %d", GetInvasionText("Near", "Perto de", "Cerca de"), zone.x, zone.y);
	ZoneText(left + 173.f, top + 93.f, text, 0, CLRDW_WHITE);
	if (zone.alive)
		sprintf_s(text, GetInvasionText("%d/%d alive", "%d/%d vivos", "%d/%d vivos"), zone.alive, zone.total);
	else
		strcpy_s(text, GetInvasionText("Cleared", "Concluida", "Completa"));
	ZoneText(left + 173.f, top + 112.f, text, 0, CLRDW_WHITE);
	if (zone.bossAlive)
		ZoneText(left + 173.f, top + 125.f, GetInvasionText("B - Boss alive", "B - Chefe vivo", "B - Jefe vivo"), 78.f, CLRDW_GOLD);
	ZoneFill(left + 174.f, top + 156.f, 32.f, 20.f, 70, 51, 33);
	ZoneFill(left + 214.f, top + 156.f, 32.f, 20.f, 70, 51, 33);
	ZoneText(left + 174.f, top + 156.f, "<", 32.f, CLRDW_GOLD);
	ZoneText(left + 214.f, top + 156.f, ">", 32.f, CLRDW_GOLD);
}

void SEASON3B::CGMInvasionManager::SetMapZones(int index, std::vector<INVASION_MAP_ZONE>& zones)
{
	auto* invasion = FindInvasion(index);
	if (!invasion)
		return;

	if (index == currentInvasion && invasion->zones.empty())
	{
		const auto boss = std::find_if(zones.begin(), zones.end(), [](const INVASION_MAP_ZONE& zone) { return zone.bossAlive; });
		if (boss != zones.end())
			m_SelectedZone = static_cast<size_t>(boss - zones.begin());
	}
	invasion->zones.swap(zones);
}
bool SEASON3B::CGMInvasionManager::RenderAgendaMap(float left, float top)
{
	const auto* invasion = FindInvasion(currentInvasion);
	if (!invasion || invasion->TimeRemaing == 0)
	{
		static const INVASION_GLOBAL_INFO idle = {};
		RenderMapPanel(left, top, idle);
		return false;
	}
	if (!invasion->zones.empty())
		HandleMapClick(left, top, *invasion);
	RenderMapPanel(left, top, *invasion);
	return true;
}
bool SEASON3B::CGMInvasionManager::RenderAgendaPortrait(float x, float y, float width, float height)
{
	const auto* invasion = FindInvasion(currentInvasion);
	if (!invasion || invasion->TimeRemaing == 0 || invasion->total_monster.empty())
		return false;

	// Use a living monster when possible. Prefer the named boss over other classes.
	const INVASION_MONSTER_INFO* chosen = nullptr;
	for (const auto& monster : invasion->total_monster)
	{
		if (monster.MonsterCount <= monster.Monster_Kill)
			continue;
		if (!chosen || monster.MonsterIndex > chosen->MonsterIndex)
			chosen = &monster;
		if (_stricmp(GetInvasionMonsterName(monster.MonsterIndex), invasion->Name.c_str()) == 0)
		{
			chosen = &monster;
			break;
		}
	}
	if (!chosen || !EnsureBossPreview(chosen->MonsterIndex))
		return false;
	RenderBossPreview3D(x, y, width, height);
	return true;
}

bool SEASON3B::CGMInvasionManager::RenderAgendaBoss(int monsterIndex, const char* name, float x, float y, float width, float height)
{
	if (monsterIndex < 0)
	{
		for (const auto& entry : InvasionInfo)
		{
			const auto& invasion = entry.second;
			if (_stricmp(invasion.Name.c_str(), name) != 0 || invasion.total_monster.empty())
				continue;
			monsterIndex = invasion.total_monster.front().MonsterIndex;
			for (const auto& monster : invasion.total_monster)
			{
				if (_stricmp(GetInvasionMonsterName(monster.MonsterIndex), name) == 0)
				{
					monsterIndex = monster.MonsterIndex;
					break;
				}
			}
			break;
		}
	}
	if (monsterIndex < 0 || monsterIndex >= MAX_MONSTER || !EnsureBossPreview(monsterIndex))
		return false;
	m_LastAgendaPreview = GetTickCount();
	RenderBossPreview3D(x, y, width, height);
	return true;
}