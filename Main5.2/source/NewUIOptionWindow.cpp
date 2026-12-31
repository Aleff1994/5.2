// NewUIOptionWindow.cpp: implementation of the CNewUIOptionWindow class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "ClientFrameRate.h"
#include "Look2MatrixSettings.h"
#include "AutoPotion.h"
#include "NewUIOptionWindow.h"
#include "Winmain.h"
#include "NewUISystem.h"
#include "ZzzTexture.h"
#include "DSPlaySound.h"
#include "Input.h"
#include "ZzzOpenData.h"
#include "ZzzInterface.h"
#include "ZzzOpenglUtil.h"
#include "pugixml.hpp"
#include "./ExternalObject/leaf/regkey.h"
#include "TextClien.h"
#include "MultiLanguage.h"
#include "GlobalText.h"
#include "CGMItemMng.h"
#include "ZzzCharacter.h"
#include "ZzzInfomation.h"
#include "CSQuest.h"
#include "QuestMng.h"
#include "SocketSystem.h"
#include "CSItemOption.h"
#include "UIJewelHarmony.h"
#include "UIManager.h"
#include "_GlobalFunctions.h"
using namespace SEASON3B;

extern BOOL g_bVSyncEnabled;
extern int targetIndexFPS;
extern float RealRenderFPS;
extern void RefreshServerWeatherVisuals();
extern CMultiLanguage* pMultiLanguage;
extern bool FogEnable;
extern bool CtrlToggle;
extern void ApplyLook2Borderless(bool enabled);

namespace
{
	Look2Matrix::Settings matrixDraft;
	Look2Matrix::Settings matrixSnapshot;
	bool matrixPlayerNames = true;
	bool matrixPlayerNamesSnapshot = true;
}

// Classic two-pane settings. The content mapping is shared by drawing and input.
static const float PRO_BASE_W=704.f, PRO_BASE_H=610.f, PRO_FRAME_H=PRO_BASE_H;
static const float PRO_NAV_X=30.f, PRO_NAV_Y=95.f, PRO_NAV_W=260.f, PRO_NAV_H=44.f, PRO_NAV_STEP=58.f;
static const float PRO_CLOSE_X=659.f, PRO_CLOSE_Y=15.f, PRO_CLOSE_W=32.f, PRO_CLOSE_H=32.f;
static const float PRO_FOOTER_Y=554.f, PRO_FOOTER_H=42.f;
static int ProNavTab(int row)
{
    static const int tabOrder[] = { 3, 0, 1, 2 };
    return tabOrder[row];
}

static int ProNavCount()
{
    return 4;
}

static constexpr float PRO_PRESET_X = 38.f;
static constexpr float PRO_PRESET_Y = 493.f;
static constexpr float PRO_PRESET_STEP = 105.f;
static constexpr float PRO_PRESET_WIDTH = 99.f;
static constexpr float PRO_PRESET_HEIGHT = 34.f;
static constexpr float PRO_VOLUME_X = 128.f;
static constexpr float PRO_VOLUME_Y = 330.f;
static constexpr float PRO_VOLUME_W = 246.f;
static constexpr float PRO_ITEM_GLOW_X = PRO_VOLUME_X;
static constexpr float PRO_ITEM_GLOW_Y = 421.f;
static float ProGameRowY(int row) { return 172.f + row * 37.f; }

static float ProVideoLanguageY() { return 261.f; }
static float ProVideoResolutionY() { return 169.f; }
static float ProVideoFpsY() { return 215.f; }

static float ProVideoToggleY(int row)
{
    return 352.f + (row % 3) * 46.f;
}

static float ProRenderingRowY(int row) { return row < 3 ? 226.f + row * 37.f : 403.f + (row - 3) * 37.f; }

static float ProTabX(int row) { return 28.f + row * 163.f; }
static float ProTabY(int row) { return 95.f; }
static float ProTabWidth() { return 154.f; }
static float ProContentX(float x) { return x + 107.f; }
static float ProContentY(float y) { return y - 15.f; }

static float ProUIScale()
{
    float sx = ((float)GetWindowsX - 18.0f) / PRO_BASE_W;
    float sy = ((float)GetWindowsY - 18.0f) / PRO_BASE_H;
    float scale = (sx < sy) ? sx : sy;
    // Keep the complete frame inside the current virtual viewport.
    const float maxScale = Look2Matrix::Active() ? 0.56f : 0.48f;
    if (scale > maxScale) scale = maxScale;
    if (scale < 0.20f) scale = 0.20f;
    return scale;
}

static void RenderLook4SettingsFrame(float x, float y, float scale)
{
    const float tx[] = { 0.f, 80.f, 308.f, 388.f };
    const float ty[] = { 0.f, 72.f, 458.f, 498.f };
    const float dx[] = { 0.f, 80.f, 820.f, 900.f };
    const float dy[] = { 0.f, 72.f, 600.f, 640.f };
    for (int row = 0; row < 3; ++row)
    {
        for (int col = 0; col < 3; ++col)
        {
            SEASON3B::RenderImageF(BITMAP_SETTINGSPRO_FRAME,
                x + dx[col]*scale, y + dy[row]*scale,
                (dx[col+1]-dx[col])*scale, (dy[row+1]-dy[row])*scale,
                tx[col], ty[row], tx[col+1]-tx[col], ty[row+1]-ty[row]);
        }
    }
}

static void RenderLook4SettingsButton(float x, float y, float w, float h, bool selected)
{
    const float u = SEASON3B::CheckMouseIn(x, y, w, h) ? 120.f : 0.f;
    EnableAlphaTest();
    glColor4f(1.f, 1.f, 1.f, 1.f);
    SEASON3B::RenderImageF(BITMAP_SETTINGSPRO_FRAME, x, y, w, h, u,
        selected ? 544.f : 500.f, 120.f, 44.f);
}

static void RenderLook4SettingsPane(float x, float y, float w, float h, bool selected = false)
{
    EnableAlphaTest();
    glColor4f(0.29f, 0.36f, 0.42f, 1.f);
    RenderColor(x, y, w, h);
    if (selected)
        glColor4f(0.33f, 0.07f, 0.065f, 1.f);
    else
        glColor4f(0.045f, 0.082f, 0.115f, 1.f);
    RenderColor(x + 1.f, y + 1.f, w - 2.f, h - 2.f);
    EndRenderColor();
    glColor4f(1.f, 1.f, 1.f, 1.f);
}

struct ProMenuFonts
{
    HFONT body = CreateFontA(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Arial Unicode MS");
    HFONT bold = CreateFontA(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Arial Unicode MS");
    HFONT title = CreateFontA(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Arial Unicode MS");

    ~ProMenuFonts()
    {
        if (body) DeleteObject(body);
        if (bold) DeleteObject(bold);
        if (title) DeleteObject(title);
    }
};

static int ProPanelWidth()
{
    return (int)(PRO_BASE_W * ProUIScale() + 0.5f);
}

static int ProPanelHeight()
{
    return (int)(PRO_FRAME_H * ProUIScale() + 0.5f);
}

// Anti-Lag usa exatamente as dimensoes e coordenadas estaveis do Look 0.
static const float LOOK4_PANEL_SCALE = 1.0f;
static const int FONT_FAMILY_COUNT = 33;
static const char* FONT_FAMILIES[FONT_FAMILY_COUNT] =
{
	"Arial",
	"Arial Unicode MS",
	"Tahoma",
	"Verdana",
	"Segoe UI",
	"Trebuchet MS",
	"Georgia",
	"Calibri",
	"Cambria",
	"Times New Roman",
	"Courier New",
	"Comic Sans MS",
	"Impact",
	"Lucida Console",
	"Lucida Sans Unicode",
	"Palatino Linotype",
	"Century Gothic",
	"Franklin Gothic Medium",
	"Garamond",
	"Book Antiqua",
	"Microsoft Sans Serif",
	"Consolas",
	"Segoe UI Semibold",
	"Segoe UI Black",
	"Arial Black",
	"Bahnschrift",
	"Candara",
	"Corbel",
	"Constantia",
	"Rockwell",
	"Bookman Old Style",
	"Monotype Corsiva",
	"Yu Gothic UI"
};

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

SEASON3B::CNewUIOptionWindow::CNewUIOptionWindow()
{
	m_pNewUIMng = NULL;
	m_Pos.x = 0;
	m_Pos.y = 0;

	m_bAutoAttack = true;
	m_bWhisperSound = false;
	m_bSlideHelp = true;
	m_iVolumeLevel = 0;
	m_iRenderLevel = GetPrivateProfileIntA("Renderer", "RenderLevel", 4, ".\\config.ini");
	if (m_iRenderLevel < 0 || m_iRenderLevel > 4) m_iRenderLevel = 4;

	m_RenderEffect = GetPrivateProfileIntA("AntiLag", "RenderEffect", 1, ".\\config.ini") != 0;
	m_RenderShadows = GetPrivateProfileIntA("AntiLag", "RenderShadows", 1, ".\\config.ini") != 0;
	m_RenderPets = GetPrivateProfileIntA("AntiLag", "RenderPets", 1, ".\\config.ini") != 0;
	m_RenderGlow = GetPrivateProfileIntA("AntiLag", "RenderGlow", 1, ".\\config.ini") != 0;
	m_RenderEquipment = GetPrivateProfileIntA("AntiLag", "RenderEquipment", 1, ".\\config.ini") != 0;
	m_RenderTerrain = GetPrivateProfileIntA("AntiLag", "RenderTerrain", 1, ".\\config.ini") != 0;
	m_RenderObjects = GetPrivateProfileIntA("AntiLag", "RenderObjects", 1, ".\\config.ini") != 0;
	m_RenderParticles = GetPrivateProfileIntA("AntiLag", "RenderParticles", 1, ".\\config.ini") != 0;
	m_iLaf0Profile = 1;
	m_iLaf0FpsLimit = GetPrivateProfileIntA("Renderer","FrameLimit",60,".\\config.ini");
	m_iLaf0FpsLimit = ClientFrameRate::limits[ClientFrameRate::Index(m_iLaf0FpsLimit)];
	m_bLaf0VSync = GetPrivateProfileIntA("Renderer", "VSync", 0, ".\\config.ini") != 0;
	m_iLaf0ViewDistance = GetPrivateProfileIntA("AntiLag", "ViewDistance", 1, ".\\config.ini");
	if (m_iLaf0ViewDistance < 0 || m_iLaf0ViewDistance > 2)
		m_iLaf0ViewDistance = 1;
	m_iLaf0TextureQuality = GetPrivateProfileIntA("Renderer", "TextureQuality", 1, ".\\config.ini");
	if (m_iLaf0TextureQuality < 0 || m_iLaf0TextureQuality > 2)
		m_iLaf0TextureQuality = 2;
	m_bLaf0Dragging = false;
	m_iFontFamily = 0;
	m_iLanguage = 0;
	if (_stricmp(g_strSelectedML.c_str(), "Eng") == 0) m_iLanguage = 1;
	else if (_stricmp(g_strSelectedML.c_str(), "Spn") == 0) m_iLanguage = 2;
	char savedFont[LF_FACESIZE] = { 0 };
	GetPrivateProfileStringA("Font", "Family", FONT_FAMILIES[0], savedFont, LF_FACESIZE, ".\\config.ini");
	for (int i = 0; i < FONT_FAMILY_COUNT; ++i)
	{
		if (_stricmp(savedFont, FONT_FAMILIES[i]) == 0)
		{
			m_iFontFamily = i;
			break;
		}
	}
	m_iLaf0DragOffsetX = 0;
	m_iLaf0DragOffsetY = 0;
	m_iProTab = 3;
	m_bProResolutionOpen = false;
	m_bProLanguageOpen = false;
	m_bProFontOpen = false;
	m_iProDraggingSlider = -1;
	m_bProCloseHandled = false;
	m_iSnapResolution = -1;
	m_iInterfaceScale = GetPrivateProfileIntA("Interface", "Scale", 100, ".\\config.ini");
	m_iProFontSize = (FontHeight > 0) ? FontHeight : 13;
	m_iScaleHUD = GetPrivateProfileIntA("Interface", "ScaleHUD", 100, ".\\config.ini");
	m_iScaleChat = GetPrivateProfileIntA("Interface", "ScaleChat", 100, ".\\config.ini");
	m_iScaleMiniMap = GetPrivateProfileIntA("Interface", "ScaleMiniMap", 100, ".\\config.ini");
	m_iScaleWindows = GetPrivateProfileIntA("Interface", "ScaleWindows", 100, ".\\config.ini");
	m_iScaleButtons = 100;
	m_iScaleTexts = GetPrivateProfileIntA("Interface", "ScaleTexts", 100, ".\\config.ini");
	m_bItemRGB = GetPrivateProfileIntA("ItemRGB", "Enabled", 0, ".\\config.ini") != 0;
	m_bItemRGBSelecting = false;
	m_iItemRGBTargetType = GetPrivateProfileIntA("ItemRGB", "TargetType", -1, ".\\config.ini");
	m_iItemColorR = GetPrivateProfileIntA("ItemRGB", "R", 255, ".\\config.ini");
	m_iItemColorG = GetPrivateProfileIntA("ItemRGB", "G", 255, ".\\config.ini");
	m_iItemColorB = GetPrivateProfileIntA("ItemRGB", "B", 255, ".\\config.ini");
	m_bShowMonsterHP = GetPrivateProfileIntA("Gameplay", "ShowMonsterHP", 1, ".\\config.ini") != 0;
	m_bShowPlayerHP = GetPrivateProfileIntA("Gameplay", "ShowPlayerHP", 1, ".\\config.ini") != 0;
	m_bCamera3D = GetPrivateProfileIntA("Common", "Camera3D", 1, ".\\config.ini") != 0;
	m_bMiniMapEnabled = GetPrivateProfileIntA("Common", "MiniMap", 1, ".\\config.ini") != 0;
	m_bServerClock = GetPrivateProfileIntA("Common", "ServerClock", 1, ".\\config.ini") != 0;
	m_bFog = GetPrivateProfileIntA("Common", "Fog", 1, ".\\config.ini") != 0;
	m_bAnisotropy = GetPrivateProfileIntA("Common", "Anisotropy", 1, ".\\config.ini") != 0;
	m_bLinearFilter = GetPrivateProfileIntA("Common", "LinearFilter", 1, ".\\config.ini") != 0;
	m_bSkillEffects = GetPrivateProfileIntA("AntiLag", "SkillEffects", 1, ".\\config.ini") != 0;
	m_bRenderMonstersNPC = GetPrivateProfileIntA("AntiLag", "RenderMonstersNPC", 1, ".\\config.ini") != 0;
	m_bRenderCharacters = GetPrivateProfileIntA("AntiLag", "RenderCharacters", 1, ".\\config.ini") != 0;
	m_bRenderWings = GetPrivateProfileIntA("AntiLag", "RenderWings", 1, ".\\config.ini") != 0;
	m_bGlobalMessages = GetPrivateProfileIntA("AntiLag", "GlobalMessages", 1, ".\\config.ini") != 0;
	m_bMonsterHPName = GetPrivateProfileIntA("Options", "MonsterHPName", 1, ".\\config.ini") != 0;
	m_bMonsterHPLevel = GetPrivateProfileIntA("Options", "MonsterHPLevel", 1, ".\\config.ini") != 0;
	m_bRankInfo = GetPrivateProfileIntA("Options", "RankInfo", 1, ".\\config.ini") != 0;
	m_bGuildLogoName = GetPrivateProfileIntA("Options", "GuildLogoName", 1, ".\\config.ini") != 0;
	m_bReduceZenVisual = GetPrivateProfileIntA("Options", "ReduceZenVisual", 0, ".\\config.ini") != 0;
	FogEnable = m_bFog;
	m_bWorldWeather = GetPrivateProfileIntA("WorldVisual", "Weather", 1, ".\\config.ini") != 0;
	m_bWorldTimeOfDay = GetPrivateProfileIntA("WorldVisual", "TimeOfDay", 1, ".\\config.ini") != 0;
	if (m_iInterfaceScale < 50 || m_iInterfaceScale > 150)
		m_iInterfaceScale = 100;
	if (m_iScaleHUD < 50 || m_iScaleHUD > 150) m_iScaleHUD = 100;
	if (m_iScaleChat < 50 || m_iScaleChat > 150) m_iScaleChat = 100;
	if (m_iScaleMiniMap < 50 || m_iScaleMiniMap > 150) m_iScaleMiniMap = 100;
	if (m_iScaleWindows < 50 || m_iScaleWindows > 150) m_iScaleWindows = 100;
	if (m_iScaleButtons < 50 || m_iScaleButtons > 150) m_iScaleButtons = 100;
	if (m_iScaleTexts < 50 || m_iScaleTexts > 150) m_iScaleTexts = 100;
	if (m_iItemColorR < 0 || m_iItemColorR > 255) m_iItemColorR = 255;
	if (m_iItemColorG < 0 || m_iItemColorG > 255) m_iItemColorG = 255;
	if (m_iItemColorB < 0 || m_iItemColorB > 255) m_iItemColorB = 255;
	if (m_iItemRGBTargetType < -1 || m_iItemRGBTargetType > MAX_ITEM) m_iItemRGBTargetType = -1;
}

SEASON3B::CNewUIOptionWindow::~CNewUIOptionWindow()
{
	Release();
}

bool SEASON3B::CNewUIOptionWindow::Create(CNewUIManager* pNewUIMng, int x, int y)
{
	if (NULL == pNewUIMng)
		return false;

	m_pNewUIMng = pNewUIMng;
	m_pNewUIMng->AddUIObj(SEASON3B::INTERFACE_OPTION, this);

	SetPos(x, y);

	LoadImages();

	SetButtonInfo();

	int savedFontSize = (13 * m_iScaleTexts + 50) / 100;
	if (savedFontSize < 8) savedFontSize = 8;
	if (savedFontSize > 24) savedFontSize = 24;
	gwinhandle->SetFontSize(savedFontSize);
	gwinhandle->SetFontFamily(FONT_FAMILIES[m_iFontFamily]);

	Show(false);

	return true;
}

void SEASON3B::CNewUIOptionWindow::SetButtonInfo()
{
	//m_BtnClose.ChangeTextBackColor(RGBA(255, 255, 255, 0));
	//m_BtnClose.ChangeButtonImgState(true, IMAGE_OPTION_BTN_CLOSE, true);
	//m_BtnClose.ChangeButtonInfo(m_Pos.x + 68, m_Pos.y + 209, 54, 30);
	//m_BtnClose.ChangeImgColor(BUTTON_STATE_UP, RGBA(255, 255, 255, 255));
	//m_BtnClose.ChangeImgColor(BUTTON_STATE_DOWN, RGBA(255, 255, 255, 255));

	resolutionList.Create(m_Pos.x + 20.f, m_Pos.y + 50.f, 4);

	fonttextList.Create(m_Pos.x + 20.f, m_Pos.y + 175.f, 3);

	LoadResolution("Data\\Resolutions.xml");
}

void SEASON3B::CNewUIOptionWindow::Release()
{
	UnloadImages();

	if (m_pNewUIMng)
	{
		m_pNewUIMng->RemoveUIObj(this);
		m_pNewUIMng = NULL;
	}
}

void SEASON3B::CNewUIOptionWindow::SetPos(int x, int y)
{
	if (gmProtect != NULL)
	{
		const int maxX=(std::max)(0,(int)GetWindowsX-ProPanelWidth());
        const int maxY=(std::max)(0,(int)GetWindowsY-ProPanelHeight());
        m_Pos.x=(std::max)(0,(std::min)(x,maxX));
        m_Pos.y=(std::max)(0,(std::min)(y,maxY));
		m_bProResolutionOpen = false;
		m_bProLanguageOpen = false;
		m_bProFontOpen = false;
		m_iProDraggingSlider = -1;
		return;
	}

	float RenderFrameX = pos_center() + 190;
	float RenderFrameY = PositionY_In_The_Mid(0) + y;

	m_Pos.x = RenderFrameX;
	m_Pos.y = RenderFrameY;

	resolutionList.SetPosition(m_Pos.x + 20.f, m_Pos.y + 56.f);

	fonttextList.SetPosition(m_Pos.x + 20.f, m_Pos.y + 179.f);
}

bool SEASON3B::CNewUIOptionWindow::UpdateMouseEvent()
{
	if (gmProtect != NULL)
		return UpdateLaf0MouseEvent();

	float RenderFrameX = m_Pos.x;
	float RenderFrameY = m_Pos.y;

	//if (m_BtnClose.UpdateMouseEvent() == true)
	//{
	//	g_pNewUISystem->Hide(SEASON3B::INTERFACE_OPTION);
	//	return false;
	//}

	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 210.0, RenderFrameY + 54.0, 15, 15))
	{
		m_RenderEffect = !m_RenderEffect;
	}
	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 210.0, RenderFrameY + 70.0, 15, 15))
	{
		m_RenderShadows = !m_RenderShadows;
	}
	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 210.0, RenderFrameY + 86.0, 15, 15))
	{
		m_RenderPets = !m_RenderPets;
	}

	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 210.0, RenderFrameY + 102.0, 15, 15))
	{
		m_RenderGlow = !m_RenderGlow;
	}
	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 210.0, RenderFrameY + 118.0, 15, 15))
	{
		m_RenderEquipment = !m_RenderEquipment;
	}
	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 210.0, RenderFrameY + 134.0, 15, 15))
	{
		m_RenderTerrain = !m_RenderTerrain;
	}
	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 210.0, RenderFrameY + 150.0, 15, 15))
	{
		m_RenderObjects = !m_RenderObjects;
	}

	if (CheckMouseIn(RenderFrameX + 108 - 8, RenderFrameY + 190, 124 + 8, 16))
	{
		int iOldValue = m_iVolumeLevel;
		if (MouseWheel > 0)
		{
			MouseWheel = 0;
			m_iVolumeLevel++;
			if (m_iVolumeLevel > 10)
			{
				m_iVolumeLevel = 10;
			}
		}
		else if (MouseWheel < 0)
		{
			MouseWheel = 0;
			m_iVolumeLevel--;
			if (m_iVolumeLevel < 0)
			{
				m_iVolumeLevel = 0;
			}
		}
		if (SEASON3B::IsRepeat(VK_LBUTTON))
		{
			int x = MouseX - (RenderFrameX + 108);
			if (x < 0)
			{
				m_iVolumeLevel = 0;
			}
			else
			{
				float fValue = (10.f * x) / 124.f;
				m_iVolumeLevel = (int)fValue + 1;
			}
		}

		if (iOldValue != m_iVolumeLevel)
		{
			SetEffectVolumeLevel(m_iVolumeLevel);
		}
	}
	if (CheckMouseIn(RenderFrameX + 100, RenderFrameY + 224, 141, 29))
	{
		if (SEASON3B::IsRepeat(VK_LBUTTON))
		{
			int x = MouseX - (RenderFrameX + 85);
			float fValue = (5.f * x) / 141.f;
			m_iRenderLevel = (int)fValue;
		}
	}

	if (resolutionList.UpdateMouseEvent())
	{
		change_resolution();
	}

	if (fonttextList.UpdateMouseEvent())
	{
		change_fontsize();
	}

	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 103.f, RenderFrameY + 166.f, 12.f, 15.f))
	{
		ChangeFontFamily(-1);
		return false;
	}
	if (SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(RenderFrameX + 213.f, RenderFrameY + 166.f, 12.f, 15.f))
	{
		ChangeFontFamily(1);
		return false;
	}

	return !CheckMouseIn(RenderFrameX, RenderFrameY, 260.0, 270.0);
}

bool SEASON3B::CNewUIOptionWindow::UpdateKeyEvent()
{
	if (g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_OPTION) == true)
	{
		if (SEASON3B::IsPress(VK_ESCAPE) == true)
		{
			if (gmProtect != NULL)
			{
				RestoreProSnapshot();
				m_bProCloseHandled = true;
			}
			g_pNewUISystem->Hide(SEASON3B::INTERFACE_OPTION);
			PlayBuffer(SOUND_CLICK01);
			return false;
		}
	}

	return true;
}

bool SEASON3B::CNewUIOptionWindow::Update()
{
	return true;
}

bool SEASON3B::CNewUIOptionWindow::Render()
{
	EnableAlphaTest();

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	RenderFrame();

	RenderContents();

	RenderButtons();

	DisableAlphaBlend();

	return true;
}

float SEASON3B::CNewUIOptionWindow::GetLayerDepth()	//. 10.5f
{
	return 10.5f;
}

float SEASON3B::CNewUIOptionWindow::GetKeyEventOrder()	// 10.f;
{
	return 10.0f;
}

void SEASON3B::CNewUIOptionWindow::CaptureProSnapshot()
{
	if (Look2Matrix::Active())
	{
		matrixSnapshot = matrixDraft;
		matrixPlayerNamesSnapshot = matrixPlayerNames;
	}
	m_iSnapResolution = resolutionList.GetCurrent();
	m_bSnapAutoAttack = m_bAutoAttack;
	m_bSnapWhisperSound = m_bWhisperSound;
	m_bSnapSlideHelp = m_bSlideHelp;
	m_iSnapVolumeLevel = m_iVolumeLevel;
	m_iSnapRenderLevel = m_iRenderLevel;
	m_bSnapRenderEffect = m_RenderEffect;
	m_bSnapRenderShadows = m_RenderShadows;
	m_bSnapRenderPets = m_RenderPets;
	m_bSnapRenderGlow = m_RenderGlow;
	m_bSnapRenderEquipment = m_RenderEquipment;
	m_bSnapRenderTerrain = m_RenderTerrain;
	m_bSnapRenderObjects = m_RenderObjects;
	m_bSnapRenderParticles = m_RenderParticles;
	m_iSnapFpsLimit = m_iLaf0FpsLimit;
	m_bSnapVSync = m_bLaf0VSync;
	m_iSnapViewDistance = m_iLaf0ViewDistance;
	m_iSnapTextureQuality = m_iLaf0TextureQuality;
	m_iSnapFontFamily = m_iFontFamily;
	m_iSnapLanguage = m_iLanguage;
	m_iSnapScaleHUD = m_iScaleHUD;
	m_iSnapScaleChat = m_iScaleChat;
	m_iSnapScaleMiniMap = m_iScaleMiniMap;
	m_iSnapScaleWindows = m_iScaleWindows;
	m_iSnapScaleButtons = 100;
	m_iSnapScaleTexts = m_iScaleTexts;
	m_bSnapItemRGB = m_bItemRGB;
	m_iSnapItemRGBTargetType = m_iItemRGBTargetType;
	m_iSnapItemColorR = m_iItemColorR;
	m_iSnapItemColorG = m_iItemColorG;
	m_iSnapItemColorB = m_iItemColorB;
	m_bSnapShowMonsterHP = m_bShowMonsterHP;
	m_bSnapShowPlayerHP = m_bShowPlayerHP;
	m_bSnapCamera3D = m_bCamera3D;

	m_bSnapMiniMapEnabled=m_bMiniMapEnabled; m_bSnapServerClock=m_bServerClock; m_bSnapFog=m_bFog;
	m_bSnapAnisotropy=m_bAnisotropy; m_bSnapLinearFilter=m_bLinearFilter; m_bSnapSkillEffects=m_bSkillEffects;
	m_bSnapRenderMonstersNPC=m_bRenderMonstersNPC; m_bSnapRenderCharacters=m_bRenderCharacters; m_bSnapRenderWings=m_bRenderWings;
	m_bSnapGlobalMessages=m_bGlobalMessages; m_bSnapMonsterHPName=m_bMonsterHPName; m_bSnapMonsterHPLevel=m_bMonsterHPLevel;
	m_bSnapRankInfo=m_bRankInfo; m_bSnapGuildLogoName=m_bGuildLogoName; m_bSnapReduceZenVisual=m_bReduceZenVisual;
	m_bSnapWorldWeather = m_bWorldWeather;
	m_bSnapWorldTimeOfDay = m_bWorldTimeOfDay;
}

void SEASON3B::CNewUIOptionWindow::RestoreProSnapshot()
{
	if (Look2Matrix::Active())
	{
		matrixDraft = matrixSnapshot;
		matrixPlayerNames = matrixPlayerNamesSnapshot;
	}
	m_bAutoAttack = m_bSnapAutoAttack;
	m_bWhisperSound = m_bSnapWhisperSound;
	m_bSlideHelp = m_bSnapSlideHelp;
	m_iVolumeLevel = m_iSnapVolumeLevel;
	m_iRenderLevel = m_iSnapRenderLevel;
	m_RenderEffect = m_bSnapRenderEffect;
	m_RenderShadows = m_bSnapRenderShadows;
	m_RenderPets = m_bSnapRenderPets;
	m_RenderGlow = m_bSnapRenderGlow;
	m_RenderEquipment = m_bSnapRenderEquipment;
	m_RenderTerrain = m_bSnapRenderTerrain;
	m_RenderObjects = m_bSnapRenderObjects;
	m_RenderParticles = m_bSnapRenderParticles;
	m_iLaf0FpsLimit = m_iSnapFpsLimit;
	m_bLaf0VSync = m_bSnapVSync;
	m_iLaf0ViewDistance = m_iSnapViewDistance;
	m_iLaf0TextureQuality = m_iSnapTextureQuality;
	m_iFontFamily = m_iSnapFontFamily;
	m_iLanguage = m_iSnapLanguage;
	m_iScaleHUD = m_iSnapScaleHUD;
	m_iScaleChat = m_iSnapScaleChat;
	m_iScaleMiniMap = m_iSnapScaleMiniMap;
	m_iScaleWindows = m_iSnapScaleWindows;
	m_iScaleButtons = 100;
	m_iScaleTexts = m_iSnapScaleTexts;
	m_bItemRGB = m_bSnapItemRGB;
	m_bItemRGBSelecting = false;
	m_iItemRGBTargetType = m_iSnapItemRGBTargetType;
	m_iItemColorR = m_iSnapItemColorR;
	m_iItemColorG = m_iSnapItemColorG;
	m_iItemColorB = m_iSnapItemColorB;
	m_bShowMonsterHP = m_bSnapShowMonsterHP;
	m_bShowPlayerHP = m_bSnapShowPlayerHP;
	m_bCamera3D = m_bSnapCamera3D;

	m_bMiniMapEnabled=m_bSnapMiniMapEnabled; m_bServerClock=m_bSnapServerClock; m_bFog=m_bSnapFog;
	m_bAnisotropy=m_bSnapAnisotropy; m_bLinearFilter=m_bSnapLinearFilter; m_bSkillEffects=m_bSnapSkillEffects;
	m_bRenderMonstersNPC=m_bSnapRenderMonstersNPC; m_bRenderCharacters=m_bSnapRenderCharacters; m_bRenderWings=m_bSnapRenderWings;
	m_bGlobalMessages=m_bSnapGlobalMessages; m_bMonsterHPName=m_bSnapMonsterHPName; m_bMonsterHPLevel=m_bSnapMonsterHPLevel;
	m_bRankInfo=m_bSnapRankInfo; m_bGuildLogoName=m_bSnapGuildLogoName; m_bReduceZenVisual=m_bSnapReduceZenVisual; FogEnable=m_bFog;
	m_bWorldWeather = m_bSnapWorldWeather;
	m_bWorldTimeOfDay = m_bSnapWorldTimeOfDay;

	if (m_iSnapResolution >= 0 && resolutionList.GetCurrent() != m_iSnapResolution)
	{
		resolutionList.SetCurrent(m_iSnapResolution);
		change_resolution();
	}

	SetEffectVolumeLevel(m_iVolumeLevel);
	gmProtect->ajust_fps_render = (BYTE)m_iLaf0FpsLimit;
	g_bVSyncEnabled = m_bLaf0VSync ? TRUE : FALSE;
	if (IsVSyncAvailable())
	{
		if (m_bLaf0VSync) EnableVSync();
		else DisableVSync();
	}

	int fontSize = (13 * m_iScaleTexts + 50) / 100;
	if (fontSize < 8) fontSize = 8;
	if (fontSize > 24) fontSize = 24;
	gwinhandle->SetFontSize(fontSize);
	gwinhandle->SetFontFamily(FONT_FAMILIES[m_iFontFamily]);

	static const char* LANG_CODE[3] = { "Por", "Eng", "Spn" };
	const bool languageChanged = g_strSelectedML != LANG_CODE[m_iLanguage];
	g_strSelectedML = LANG_CODE[m_iLanguage];
	if (!Look2Matrix::Active() || languageChanged)
		ReloadRuntimeLanguage();
}

void SEASON3B::CNewUIOptionWindow::OpenningProcess()
{
	if (gmProtect != NULL)
	{
		SetPos(((int)GetWindowsX - ProPanelWidth()) / 2, ((int)GetWindowsY - ProPanelHeight()) / 2);
		m_bLaf0Dragging = false;
		m_bProResolutionOpen = false;
		m_bProLanguageOpen = false;
		m_bProFontOpen = false;
		m_iProDraggingSlider = -1;
		m_bProCloseHandled = false;

		m_iLaf0FpsLimit = GetPrivateProfileIntA("Renderer", "FrameLimit", 60, ".\\config.ini");
		m_iLaf0FpsLimit = ClientFrameRate::limits[ClientFrameRate::Index(m_iLaf0FpsLimit)];

		m_bLaf0VSync = GetPrivateProfileIntA("Renderer", "VSync", g_bVSyncEnabled ? 1 : 0, ".\\config.ini") != 0;
		m_RenderEffect = GetPrivateProfileIntA("AntiLag", "RenderEffect", m_RenderEffect ? 1 : 0, ".\\config.ini") != 0;
		m_RenderShadows = GetPrivateProfileIntA("AntiLag", "RenderShadows", m_RenderShadows ? 1 : 0, ".\\config.ini") != 0;
		m_RenderPets = GetPrivateProfileIntA("AntiLag", "RenderPets", m_RenderPets ? 1 : 0, ".\\config.ini") != 0;
		m_RenderGlow = GetPrivateProfileIntA("AntiLag", "RenderGlow", m_RenderGlow ? 1 : 0, ".\\config.ini") != 0;
		m_RenderEquipment = GetPrivateProfileIntA("AntiLag", "RenderEquipment", m_RenderEquipment ? 1 : 0, ".\\config.ini") != 0;
		m_RenderTerrain = GetPrivateProfileIntA("AntiLag", "RenderTerrain", m_RenderTerrain ? 1 : 0, ".\\config.ini") != 0;
		m_RenderObjects = GetPrivateProfileIntA("AntiLag", "RenderObjects", m_RenderObjects ? 1 : 0, ".\\config.ini") != 0;
		m_RenderParticles = GetPrivateProfileIntA("AntiLag", "RenderParticles", m_RenderParticles ? 1 : 0, ".\\config.ini") != 0;
		m_iLaf0ViewDistance = GetPrivateProfileIntA("AntiLag", "ViewDistance", m_iLaf0ViewDistance, ".\\config.ini");
		if (m_iLaf0ViewDistance < 0 || m_iLaf0ViewDistance > 2) m_iLaf0ViewDistance = 1;
		m_iRenderLevel = GetPrivateProfileIntA("Renderer", "RenderLevel", m_iRenderLevel, ".\\config.ini");
		if (m_iRenderLevel < 0 || m_iRenderLevel > 4) m_iRenderLevel = 4;
		m_iLaf0TextureQuality = GetPrivateProfileIntA("Renderer", "TextureQuality", m_iLaf0TextureQuality, ".\\config.ini");
		if (m_iLaf0TextureQuality < 0 || m_iLaf0TextureQuality > 2) m_iLaf0TextureQuality = 2;

		m_iScaleHUD = GetPrivateProfileIntA("Interface", "ScaleHUD", m_iScaleHUD, ".\\config.ini");
		m_iScaleChat = GetPrivateProfileIntA("Interface", "ScaleChat", m_iScaleChat, ".\\config.ini");
		m_iScaleMiniMap = GetPrivateProfileIntA("Interface", "ScaleMiniMap", m_iScaleMiniMap, ".\\config.ini");
		m_iScaleWindows = GetPrivateProfileIntA("Interface", "ScaleWindows", m_iScaleWindows, ".\\config.ini");
		m_iScaleButtons = GetPrivateProfileIntA("Interface", "ScaleButtons", m_iScaleButtons, ".\\config.ini");
		m_iScaleTexts = GetPrivateProfileIntA("Interface", "ScaleTexts", m_iScaleTexts, ".\\config.ini");
		m_bItemRGB = GetPrivateProfileIntA("ItemRGB", "Enabled", m_bItemRGB ? 1 : 0, ".\\config.ini") != 0;
		m_bItemRGBSelecting = false;
		m_iItemRGBTargetType = GetPrivateProfileIntA("ItemRGB", "TargetType", m_iItemRGBTargetType, ".\\config.ini");
		m_iItemColorR = GetPrivateProfileIntA("ItemRGB", "R", m_iItemColorR, ".\\config.ini");
		m_iItemColorG = GetPrivateProfileIntA("ItemRGB", "G", m_iItemColorG, ".\\config.ini");
		m_iItemColorB = GetPrivateProfileIntA("ItemRGB", "B", m_iItemColorB, ".\\config.ini");
		if (m_iScaleHUD < 50 || m_iScaleHUD > 150) m_iScaleHUD = 100;
		if (m_iScaleChat < 50 || m_iScaleChat > 150) m_iScaleChat = 100;
		if (m_iScaleMiniMap < 50 || m_iScaleMiniMap > 150) m_iScaleMiniMap = 100;
		if (m_iScaleWindows < 50 || m_iScaleWindows > 150) m_iScaleWindows = 100;
		if (m_iScaleButtons < 50 || m_iScaleButtons > 150) m_iScaleButtons = 100;
		if (m_iScaleTexts < 50 || m_iScaleTexts > 150) m_iScaleTexts = 100;
		if (m_iItemColorR < 0 || m_iItemColorR > 255) m_iItemColorR = 255;
		if (m_iItemColorG < 0 || m_iItemColorG > 255) m_iItemColorG = 255;
		if (m_iItemColorB < 0 || m_iItemColorB > 255) m_iItemColorB = 255;
		if (m_iItemRGBTargetType < -1 || m_iItemRGBTargetType > MAX_ITEM) m_iItemRGBTargetType = -1;

		m_bShowMonsterHP = GetPrivateProfileIntA("Gameplay", "ShowMonsterHP", m_bShowMonsterHP ? 1 : 0, ".\\config.ini") != 0;
		m_bShowPlayerHP = GetPrivateProfileIntA("Gameplay", "ShowPlayerHP", m_bShowPlayerHP ? 1 : 0, ".\\config.ini") != 0;
		m_bCamera3D = CameraFactorPtr->IsEnable();
		m_bMiniMapEnabled=GetPrivateProfileIntA("Common","MiniMap",m_bMiniMapEnabled?1:0,".\\config.ini")!=0;
		m_bServerClock=GetPrivateProfileIntA("Common","ServerClock",m_bServerClock?1:0,".\\config.ini")!=0;
		m_bFog=GetPrivateProfileIntA("Common","Fog",m_bFog?1:0,".\\config.ini")!=0;
		m_bAnisotropy=GetPrivateProfileIntA("Common","Anisotropy",m_bAnisotropy?1:0,".\\config.ini")!=0;
		m_bLinearFilter=GetPrivateProfileIntA("Common","LinearFilter",m_bLinearFilter?1:0,".\\config.ini")!=0;
		m_bSkillEffects=GetPrivateProfileIntA("AntiLag","SkillEffects",m_bSkillEffects?1:0,".\\config.ini")!=0;
		m_bRenderMonstersNPC=GetPrivateProfileIntA("AntiLag","RenderMonstersNPC",m_bRenderMonstersNPC?1:0,".\\config.ini")!=0;
		m_bRenderCharacters=GetPrivateProfileIntA("AntiLag","RenderCharacters",m_bRenderCharacters?1:0,".\\config.ini")!=0;
		m_bRenderWings=GetPrivateProfileIntA("AntiLag","RenderWings",m_bRenderWings?1:0,".\\config.ini")!=0;
		m_bGlobalMessages=GetPrivateProfileIntA("AntiLag","GlobalMessages",m_bGlobalMessages?1:0,".\\config.ini")!=0;
		m_bMonsterHPName=GetPrivateProfileIntA("Options","MonsterHPName",m_bMonsterHPName?1:0,".\\config.ini")!=0;
		m_bMonsterHPLevel=GetPrivateProfileIntA("Options","MonsterHPLevel",m_bMonsterHPLevel?1:0,".\\config.ini")!=0;
		m_bRankInfo=GetPrivateProfileIntA("Options","RankInfo",m_bRankInfo?1:0,".\\config.ini")!=0;
		m_bGuildLogoName=GetPrivateProfileIntA("Options","GuildLogoName",m_bGuildLogoName?1:0,".\\config.ini")!=0;
		m_bReduceZenVisual=GetPrivateProfileIntA("Options","ReduceZenVisual",m_bReduceZenVisual?1:0,".\\config.ini")!=0;
		FogEnable=m_bFog;
		m_bWorldWeather = GetPrivateProfileIntA("WorldVisual", "Weather", m_bWorldWeather ? 1 : 0, ".\\config.ini") != 0;
		m_bWorldTimeOfDay = GetPrivateProfileIntA("WorldVisual", "TimeOfDay", m_bWorldTimeOfDay ? 1 : 0, ".\\config.ini") != 0;

		m_iLanguage = 0;
		if (_stricmp(g_strSelectedML.c_str(), "Eng") == 0) m_iLanguage = 1;
		else if (_stricmp(g_strSelectedML.c_str(), "Spn") == 0) m_iLanguage = 2;

		if (Look2Matrix::Active())
		{
			matrixDraft = Look2Matrix::Current();
			matrixDraft.autoCtrl = CtrlToggle;
			matrixDraft.autoPotion = gAutoPotion.IsEnabled();
			matrixDraft.playerShadow = m_RenderShadows ? matrixDraft.playerShadow : 0;
			matrixDraft.monsterShadow = matrixDraft.monsterShadow && m_RenderShadows;
			matrixPlayerNames = gmProtect->m_RenderCharacterName != 0;
		}
		CaptureProSnapshot();
	}
}

void SEASON3B::CNewUIOptionWindow::ClosingProcess()
{
	if (gmProtect != NULL)
	{
		// OK/Cancel/X handle themselves. Any external close behaves like Cancel.
		if (!m_bProCloseHandled)
			RestoreProSnapshot();
		m_bProCloseHandled = false;
		return;
	}

	WritePrivateProfileStringA("AntiLag", "RenderShadows", m_RenderShadows ? "1" : "0", ".\\config.ini");
	WritePrivateProfileStringA("AntiLag", "RenderPets", m_RenderPets ? "1" : "0", ".\\config.ini");
	WritePrivateProfileStringA("AntiLag", "RenderGlow", m_RenderGlow ? "1" : "0", ".\\config.ini");
	SaveOptions();
}

void SEASON3B::CNewUIOptionWindow::SetGameOptions(BYTE GameOption)
{
	if ((GameOption & AUTOATTACK_ON) == AUTOATTACK_ON)
	{
		this->SetAutoAttack(true);
	}
	else
	{
		this->SetAutoAttack(false);
	}

	if ((GameOption & WHISPER_SOUND_ON) == WHISPER_SOUND_ON)
	{
		this->SetWhisperSound(true);
	}
	else
	{
		this->SetWhisperSound(false);
	}

	if ((GameOption & SLIDE_HELP_ON) == SLIDE_HELP_ON)
	{
		this->SetSlideHelp(true);
	}
	else
	{
		this->SetSlideHelp(false);
	}

	if ((GameOption & RENDER_EFFECT_ON) == RENDER_EFFECT_ON)
	{
		this->SetRenderEffect(true);
	}
	else
	{
		this->SetRenderEffect(false);
	}

	if ((GameOption & RENDER_EQUIPMENT_ON) == RENDER_EQUIPMENT_ON)
	{
		this->SetRenderEquipment(true);
	}
	else
	{
		this->SetRenderEquipment(false);
	}

	if ((GameOption & RENDER_TERRAIN_ON) == RENDER_TERRAIN_ON)
	{
		this->SetRenderTerrain(true);
	}
	else
	{
		this->SetRenderTerrain(false);
	}

	if ((GameOption & RENDER_OBJECTS_ON) == RENDER_OBJECTS_ON)
	{
		this->SetRenderObjects(true);
	}
	else
	{
		this->SetRenderObjects(false);
	}
}

void SEASON3B::CNewUIOptionWindow::LoadImages()
{
	LoadBitmap("Interface\\newui_button_close.tga", IMAGE_OPTION_BTN_CLOSE, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\ApprovedFrame.jpg", IMAGE_OPTION_FRAME_BACK, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_msgbox_bottom.tga", IMAGE_OPTION_FRAME_DOWN, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_option_top.tga", IMAGE_OPTION_FRAME_UP, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_option_back06(L).tga", IMAGE_OPTION_FRAME_LEFT, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_option_back06(R).tga", IMAGE_OPTION_FRAME_RIGHT, GL_LINEAR);
	LoadBitmap("Interface\\newui_option_line.jpg", IMAGE_OPTION_LINE, GL_LINEAR);
	LoadBitmap("Interface\\newui_option_point.tga", IMAGE_OPTION_POINT, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_option_check.tga", IMAGE_OPTION_BTN_CHECK, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_option_effect03.tga", IMAGE_OPTION_EFFECT_BACK, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_option_effect04.tga", IMAGE_OPTION_EFFECT_COLOR, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_option_volume01.tga", IMAGE_OPTION_VOLUME_BACK, GL_LINEAR);
	LoadBitmap("Interface\\SettingsMatrix\\newui_option_volume02.tga", IMAGE_OPTION_VOLUME_COLOR, GL_LINEAR);

	LoadBitmap("Interface\\HUD\\checkbox.tga", IMAGE_CHECK_LIVE);
	LoadBitmap("Interface\\HUD\\uncheckbox.tga", IMAGE_UNCHECK_LIVE);
	LoadBitmap("Interface\\HUD\\button_arrow_L.tga", IMAGE_FONT_ARROW_LEFT, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\HUD\\button_arrow_R.tga", IMAGE_FONT_ARROW_RIGHT, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap(Look2Matrix::Active() ? "Interface\\SettingsPro\\Look2Steel.tga" : gmProtect->LookAndFeel == 4 ? "Interface\\HUD\\Look-4\\LegendHUD\\DreamMenus.tga" : "Interface\\SettingsPro\\settings_frame.tga", BITMAP_SETTINGSPRO_FRAME, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\nav_active.tga", BITMAP_SETTINGSPRO_NAV_ACTIVE, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\dropdown.tga", BITMAP_SETTINGSPRO_DROPDOWN, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\switch_on.tga", BITMAP_SETTINGSPRO_SWITCH_ON, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\switch_off.tga", BITMAP_SETTINGSPRO_SWITCH_OFF, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\minus.tga", BITMAP_SETTINGSPRO_MINUS, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\plus.tga", BITMAP_SETTINGSPRO_PLUS, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\slider.tga", BITMAP_SETTINGSPRO_SLIDER, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\slider_knob.tga", BITMAP_SETTINGSPRO_KNOB, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\button.tga", BITMAP_SETTINGSPRO_BUTTON, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\button_hover.tga", BITMAP_SETTINGSPRO_BUTTON_HOVER, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\close.tga", BITMAP_SETTINGSPRO_CLOSE, GL_LINEAR, GL_CLAMP_TO_EDGE);
	LoadBitmap("Interface\\SettingsPro\\server_time.tga", BITMAP_SERVER_TIME_PANEL, GL_LINEAR, GL_CLAMP_TO_EDGE);
	// O painel avancado continua disponivel nos Looks 0 e 4, mas cada Look
	// carrega seu proprio arquivo. Assim a arte da interface pode evoluir sem
	// substituir a interface compartilhada pelo Look 0.
	if (gmProtect != NULL && gmProtect->LookAndFeel == 4)
	{
		LoadBitmap("Interface\\Look-4\\laf0_antilag_panel.tga", BITMAP_LAF0_ANTILAG_PANEL, GL_LINEAR, GL_CLAMP_TO_EDGE);
	}
	else
	{
		LoadBitmap("Interface\\laf0_antilag_panel.tga", BITMAP_LAF0_ANTILAG_PANEL, GL_LINEAR, GL_CLAMP_TO_EDGE);
	}
}

void SEASON3B::CNewUIOptionWindow::UnloadImages()
{
	DeleteBitmap(BITMAP_LAF0_ANTILAG_PANEL);
	DeleteBitmap(BITMAP_SETTINGSPRO_FRAME);
	DeleteBitmap(BITMAP_SETTINGSPRO_NAV_ACTIVE);
	DeleteBitmap(BITMAP_SETTINGSPRO_DROPDOWN);
	DeleteBitmap(BITMAP_SETTINGSPRO_SWITCH_ON);
	DeleteBitmap(BITMAP_SETTINGSPRO_SWITCH_OFF);
	DeleteBitmap(BITMAP_SETTINGSPRO_MINUS);
	DeleteBitmap(BITMAP_SETTINGSPRO_PLUS);
	DeleteBitmap(BITMAP_SETTINGSPRO_SLIDER);
	DeleteBitmap(BITMAP_SETTINGSPRO_KNOB);
	DeleteBitmap(BITMAP_SETTINGSPRO_BUTTON);
	DeleteBitmap(BITMAP_SETTINGSPRO_BUTTON_HOVER);
	DeleteBitmap(BITMAP_SETTINGSPRO_CLOSE);
	DeleteBitmap(BITMAP_SERVER_TIME_PANEL);
	DeleteBitmap(IMAGE_FONT_ARROW_LEFT);
	DeleteBitmap(IMAGE_FONT_ARROW_RIGHT);
	DeleteBitmap(IMAGE_OPTION_BTN_CLOSE);
	DeleteBitmap(IMAGE_OPTION_FRAME_BACK);
	DeleteBitmap(IMAGE_OPTION_FRAME_DOWN);
	DeleteBitmap(IMAGE_OPTION_FRAME_UP);
	DeleteBitmap(IMAGE_OPTION_FRAME_LEFT);
	DeleteBitmap(IMAGE_OPTION_FRAME_RIGHT);
	DeleteBitmap(IMAGE_OPTION_LINE);
	DeleteBitmap(IMAGE_OPTION_POINT);
	DeleteBitmap(IMAGE_OPTION_BTN_CHECK);
	DeleteBitmap(IMAGE_OPTION_EFFECT_BACK);
	DeleteBitmap(IMAGE_OPTION_EFFECT_COLOR);
	DeleteBitmap(IMAGE_OPTION_VOLUME_BACK);
	DeleteBitmap(IMAGE_OPTION_VOLUME_COLOR);
}

namespace
{
    // Pixel bounds in the installed 1024 x 1024 Look2Steel.OZT atlas.
    struct MatrixSprite { float x, y, w, h; };
    constexpr MatrixSprite steelFrame = {18.f, 18.f, 988.f, 800.f};
    constexpr MatrixSprite steelButton = {36.f, 883.f, 273.f, 74.f};
    constexpr MatrixSprite steelSelected = {346.f, 882.f, 268.f, 75.f};
    constexpr MatrixSprite steelOff = {661.f, 883.f, 73.f, 73.f};
    constexpr MatrixSprite steelOn = {789.f, 884.f, 73.f, 72.f};
    constexpr MatrixSprite steelClose = {914.f, 883.f, 75.f, 73.f};

    void DrawMatrixSprite(const MatrixSprite& sprite, float x, float y, float w, float h)
    {
        EnableAlphaTest();
        glColor4f(1.f, 1.f, 1.f, 1.f);
        RenderBitmap(BITMAP_SETTINGSPRO_FRAME, x, y, w, h,
            sprite.x / 1024.f, sprite.y / 1024.f, sprite.w / 1024.f, sprite.h / 1024.f,
            true, true, 0.f);
    }
}

void SEASON3B::CNewUIOptionWindow::RenderFrame()
{
    if(gmProtect != NULL)
    {
        const float ps=ProUIScale(),x=static_cast<float>(m_Pos.x),y=static_cast<float>(m_Pos.y);
        EnableAlphaTest();glColor4f(1.f,1.f,1.f,1.f);
        const float panelW = static_cast<float>(ProPanelWidth());
        const float panelH = static_cast<float>(ProPanelHeight());
        const auto plate = [&](float px, float py, float width, float height, bool selected)
        {
            EnableAlphaTest();
            glColor4f(0.49f, 0.45f, 0.37f, 1.f);
            RenderColor(px, py, width, height);
            if (selected)
                glColor4f(0.25f, 0.23f, 0.20f, 1.f);
            else
                glColor4f(0.085f, 0.09f, 0.10f, 1.f);
            RenderColor(px + 1.f, py + 1.f, width - 2.f, height - 2.f);
            glColor4f(0.38f, 0.36f, 0.32f, 1.f);
            RenderColor(px + 2.f, py + 2.f, width - 4.f, 1.f);
            EndRenderColor();
            EnableAlphaTest();
            glColor4f(1.f, 1.f, 1.f, 1.f);
        };

        const auto fill = [&](float px, float py, float w, float h, GLfloat r, GLfloat g, GLfloat b, GLfloat a)
        {
            EnableAlphaTest(false);
            glColor4f(r, g, b, a);
            RenderColor(px, py, w, h);
            EndRenderColor();
        };
        if (Look2Matrix::Active())
        {
            DrawMatrixSprite(steelFrame, x, y, panelW, panelH);
            DrawMatrixSprite(steelClose, x + PRO_CLOSE_X * ps, y + PRO_CLOSE_Y * ps,
                PRO_CLOSE_W * ps, PRO_CLOSE_H * ps);
            return;
        }
        fill(x, y, panelW, panelH, .50f, .41f, .28f, 1.f);
        fill(x + 1, y + 1, panelW - 2, panelH - 2, .069f, .068f, .063f, 1.f);
        glColor4f(1.f, 1.f, 1.f, 1.f);
        RenderImageF(IMAGE_OPTION_FRAME_BACK, x + 5.f, y + 5.f, panelW - 10.f, panelH - 10.f);
        fill(x + 5, y + 5, panelW - 10, panelH - 10, .028f, .027f, .024f, .67f);
        fill(x + 5, y + 5, panelW - 10, 70.f * ps, .15f, .12f, .085f, 1.f);
        fill(x + 5, y + 75.f * ps, panelW - 10, 1.f, .50f, .40f, .25f, 1.f);
        fill(x + 10, y + 145.f * ps, panelW - 20, 375.f * ps, .055f, .050f, .044f, .92f);
        fill(x + 5, y + 525.f * ps, panelW - 10, 1.f, .44f, .35f, .23f, 1.f);
        fill(x + 5, y + 526.f * ps, panelW - 10, panelH - 526.f * ps - 5, .09f, .081f, .065f, 1.f);
        for (const float edge : { x, x + panelW - 13.f })
        {
            fill(edge, y, 13.f, 2.f, .76f, .62f, .38f, 1.f);
            fill(edge, y + panelH - 2.f, 13.f, 2.f, .76f, .62f, .38f, 1.f);
        }

        for (int i = 0; i < ProNavCount(); ++i)
        {
            const float nx = x + ProTabX(i)*ps;
            const float ny = y + ProTabY(i)*ps;
            plate(nx, ny, ProTabWidth()*ps, PRO_NAV_H*ps,
                ProNavTab(i) == m_iProTab || (Look2Matrix::Active() && ((ProNavTab(i) == 2 && m_iProTab == 4) || (ProNavTab(i) == 1 && m_iProTab == 5))) || CheckMouseIn(nx, ny, ProTabWidth()*ps, PRO_NAV_H*ps));
        }
        if (Look2Matrix::Active())
        {
            for (float bx : { 32.f, 277.f, 522.f })
            {
                const float fx = x + bx * ps, fy = y + 545.f * ps;
                plate(fx, fy, 150.f * ps, 40.f * ps,
                    CheckMouseIn(fx, fy, 150.f * ps, 40.f * ps));
            }
        }
        else
        {
            const float footerX[] = { 354.f, -35.f };
            for (const float fx : footerX)
            {
                const float bx = x + ProContentX(fx)*ps;
                const float by = y + ProContentY(PRO_FOOTER_Y)*ps;
                plate(bx, by, 150.f*ps, PRO_FOOTER_H*ps,
                    CheckMouseIn(bx, by, 150.f*ps, PRO_FOOTER_H*ps));
            }
        }
        RenderBitmap(BITMAP_SETTINGSPRO_CLOSE,x+PRO_CLOSE_X*ps,y+PRO_CLOSE_Y*ps,PRO_CLOSE_W*ps,PRO_CLOSE_H*ps,0.f,0.f,1.f,1.f,true,true,0.f);
        return;
    }

	window_backmsg(m_Pos.x, m_Pos.y, 260.f, 270.f);

	// Faixas desenhadas por codigo: mantem o cliente leve e todos os elementos
	// presos a mesma origem da janela durante o movimento.
	RenderTable(m_Pos.x + 10.f, m_Pos.y + 25.f, 240.f, 25.f);

	RenderTable(m_Pos.x + 15.f, m_Pos.y + 52.f, 75.f, 108.f);

	RenderTable(m_Pos.x + 15.f, m_Pos.y + 174.f, 75.f, 81.f);

	int Bitmap_point_draw = CNewUICursedTempleSystem::IMAGE_CURSEDTEMPLESYSTEM_MINIMAPICON_HOLYITEM_PC;

	RenderBitmap(Bitmap_point_draw, ((float)m_Pos.x + 18.f), (float)m_Pos.y + 39.f, 8.f, 8.f, 0.f, 0.f, 14.f / 16.f, 14.f / 16.f);

	RenderBitmap(Bitmap_point_draw, ((float)m_Pos.x + 18.f), (float)m_Pos.y + 161.f, 8.f, 8.f, 0.f, 0.f, 14.f / 16.f, 14.f / 16.f);

	resolutionList.Render();

	fonttextList.Render();
}


void SEASON3B::CNewUIOptionWindow::RenderContents()
{
	if (gmProtect != NULL)
	{
		RenderLaf0Contents();
		return;
	}

	float RenderFrameX = m_Pos.x;
	float RenderFrameY = m_Pos.y;

	g_pRenderText->SetBgColor(0);
	g_pRenderText->SetFont(g_hFontBold);
	g_pRenderText->SetTextColor(CLRDW_GOLD);

	// TÃ­tulo principal carregado conforme o idioma selecionado.
	g_pRenderText->RenderText(RenderFrameX + 130, RenderFrameY + 10, gTextClien.TextClien_Khac[10], 0, 0, 8);

	// Sub-t?tulos (Original: gTextClien.TextClien_Khac[4] e [5])
	g_pRenderText->RenderText(RenderFrameX + 30, RenderFrameY + 39, gTextClien.TextClien_Khac[11]);
	g_pRenderText->RenderText(RenderFrameX + 30, RenderFrameY + 161, gTextClien.TextClien_Khac[12]);

	g_pRenderText->SetFont(g_hFont);
	g_pRenderText->SetTextColor(255, 255, 255, 255);
	g_pRenderText->SetBgColor(0);

	// --- OP??ES DE SISTEMA ---
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 54, gTextClien.TextClien_Khac[13], 0, 15);
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 70, gTextClien.TextClien_Khac[14], 0, 15);
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 86, gTextClien.TextClien_Khac[15], 0, 15);

	// --- OP??ES ANTI-LAG (Onde dava NULL nas gTextClien.TextClien_Khac[6..9]) ---
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 102, gTextClien.TextClien_Khac[16], 0, 15);
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 118, gTextClien.TextClien_Khac[17], 0, 15);
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 134, gTextClien.TextClien_Khac[18], 0, 15);
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 150, gTextClien.TextClien_Khac[19], 0, 15);
	g_pRenderText->SetTextColor(255, 224, 145, 255);
	char fontLabel[64];
	sprintf_s(fontLabel, "%s", FONT_FAMILIES[m_iFontFamily]);
	RenderImage(IMAGE_FONT_ARROW_LEFT, RenderFrameX + 103.f, RenderFrameY + 166.f,
		11.f, 14.f, 0.f, 0.f, 1.f, 1.f);
	g_pRenderText->RenderText(RenderFrameX + 116, RenderFrameY + 167, fontLabel, 96, 15, RT3_SORT_CENTER);
	RenderImage(IMAGE_FONT_ARROW_RIGHT, RenderFrameX + 213.f, RenderFrameY + 166.f,
		11.f, 14.f, 0.f, 0.f, 1.f, 1.f);

	// --- V?DEO & SOM ---
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 180, gTextClien.TextClien_Khac[20]);
	g_pRenderText->RenderText(RenderFrameX + 100, RenderFrameY + 214, gTextClien.TextClien_Khac[21]);
}

void SEASON3B::CNewUIOptionWindow::RenderChecked(float RenderFrameX, float RenderFrameY, bool bEnable)
{
	if (bEnable)
		RenderImage(IMAGE_CHECK_LIVE, RenderFrameX, RenderFrameY, 15.0, 15.0, 0.0, 0.0, 0.75, 0.75);
	else
		RenderImage(IMAGE_UNCHECK_LIVE, RenderFrameX, RenderFrameY, 15.0, 15.0, 0.0, 0.0, 0.75, 0.75);
}

void SEASON3B::CNewUIOptionWindow::RenderButtons()
{
	if (gmProtect != NULL)
	{
		RenderLaf0Buttons();
		return;
	}

	float RenderFrameX = m_Pos.x;
	float RenderFrameY = m_Pos.y;

	RenderChecked(RenderFrameX + 210.0, RenderFrameY + 54.0, !m_RenderEffect);

	RenderChecked(RenderFrameX + 210.0, RenderFrameY + 70.0, !m_RenderShadows);

	RenderChecked(RenderFrameX + 210.0, RenderFrameY + 86.0, !m_RenderPets);

	RenderChecked(RenderFrameX + 210.0, RenderFrameY + 102.0, !m_RenderGlow);

	RenderChecked(RenderFrameX + 210.0, RenderFrameY + 118.0, !m_RenderEquipment);

	RenderChecked(RenderFrameX + 210.0, RenderFrameY + 134.0, !m_RenderTerrain);

	RenderChecked(RenderFrameX + 210.0, RenderFrameY + 150.0, !m_RenderObjects);


	RenderImage(IMAGE_OPTION_VOLUME_BACK, RenderFrameX + 108, RenderFrameY + 190, 124.f, 16.f);

	if (m_iVolumeLevel > 0)
	{
		RenderImage(IMAGE_OPTION_VOLUME_COLOR, RenderFrameX + 108, RenderFrameY + 190, 124.f * 0.1f * (m_iVolumeLevel), 16.f);
	}

	RenderImage(IMAGE_OPTION_EFFECT_BACK, RenderFrameX + 100, RenderFrameY + 224, 141.f, 29.f);

	if (m_iRenderLevel >= 0)
	{
		RenderImage(IMAGE_OPTION_EFFECT_COLOR, RenderFrameX + 100, RenderFrameY + 224, 141.f * 0.2f * (m_iRenderLevel + 1), 29.f);
	}
}

bool SEASON3B::CNewUIOptionWindow::UpdateLaf0MouseEvent()
{
	return UpdateProTabMouseEvent();
}

void SEASON3B::CNewUIOptionWindow::SetProTab(int tab)
{
	if(tab>=0 && tab<ProNavCount()) m_iProTab=tab;
	m_bProResolutionOpen=false;
	m_bProLanguageOpen=false;
	m_bProFontOpen=false;
	m_bItemRGBSelecting=false;
	m_iProDraggingSlider=-1;
}

void SEASON3B::CNewUIOptionWindow::CycleFpsLimit()
{
	const int next = (ClientFrameRate::Index(m_iLaf0FpsLimit) + 1) % ClientFrameRate::count;
	m_iLaf0FpsLimit = ClientFrameRate::limits[next];
	if (m_iLaf0FpsLimit == 120) m_bLaf0VSync = false;
}

void SEASON3B::CNewUIOptionWindow::SaveInterfaceScale()
{
	char v[16]; sprintf_s(v,"%d",m_iInterfaceScale);
	WritePrivateProfileStringA("Interface","Scale",v,".\\config.ini");
}

bool SEASON3B::CNewUIOptionWindow::UpdateProTabMouseEvent()
{
    if (Look2Matrix::Active()) return MatrixMenu(true);
    const float x=(float)m_Pos.x, y=(float)m_Pos.y, ps=ProUIScale();
#define HX(v) (x+ProContentX(v)*ps)
#define HY(v) (y+ProContentY(v)*ps)
#define HS(v) ((v)*ps)

    // Listas abertas ficam acima dos demais controles e usam exatamente
    // as mesmas coordenadas usadas no render.
    if(m_iProTab==0 && m_bProLanguageOpen)
    {
        if(SEASON3B::IsPress(VK_LBUTTON))
        {
            for(int i=0;i<3;++i)
            {
                if(CheckMouseIn(HX(205.f),HY(ProVideoLanguageY()+34.f+i*26.f),HS(250.f),HS(26.f)))
                {
                    m_iLanguage=i;
                    static const char* code[3]={"Por","Eng","Spn"};
                    g_strSelectedML=code[m_iLanguage];
                    ReloadRuntimeLanguage();
                    m_bProLanguageOpen=false;
                    PlayBuffer(SOUND_CLICK01);
                    return false;
                }
            }
            if(!CheckMouseIn(HX(205.f),HY(ProVideoLanguageY()),HS(250.f),HS(112.f)))
                m_bProLanguageOpen=false;
        }
        return false;
    }

    if(m_iProTab==0 && m_bProResolutionOpen)
    {
        int visible=(int)m_ProResolutions.size(); if(visible>3)visible=3;
        int first=resolutionList.GetCurrent()-1; if(first<0)first=0;
        int mf=(int)m_ProResolutions.size()-visible; if(first>mf)first=mf; if(first<0)first=0;
        if(SEASON3B::IsPress(VK_LBUTTON))
        {
            for(int i=0;i<visible;++i)
            {
                if(CheckMouseIn(HX(205.f),HY(ProVideoResolutionY()+34.f+i*24.f),HS(250.f),HS(24.f)))
                {
                    resolutionList.SetCurrent(first+i);
                    m_bProResolutionOpen=false;
                    change_resolution();
                    PlayBuffer(SOUND_CLICK01);
                    return false;
                }
            }
            if(!CheckMouseIn(HX(205.f),HY(ProVideoResolutionY()),HS(250.f),HS(34.f+visible*24.f)))
                m_bProResolutionOpen=false;
        }
        return false;
    }

    // Arraste apenas pelo titulo. Abas e X nao fazem a janela andar.
    if(SEASON3B::IsPress(VK_LBUTTON) &&
       CheckMouseIn(x+62.f*ps,y+8.f*ps,780.f*ps,38.f*ps) &&
       !CheckMouseIn(x+PRO_CLOSE_X*ps,y+PRO_CLOSE_Y*ps,HS(PRO_CLOSE_W),HS(PRO_CLOSE_H)))
    {
        m_bLaf0Dragging=true;
        m_iLaf0DragOffsetX=(int)MouseX-m_Pos.x;
        m_iLaf0DragOffsetY=(int)MouseY-m_Pos.y;
        return false;
    }
    if(m_bLaf0Dragging && MouseLButton)
    {
        SetPos((int)MouseX-m_iLaf0DragOffsetX,(int)MouseY-m_iLaf0DragOffsetY);
        return false;
    }
    if(!MouseLButton) m_bLaf0Dragging=false;

    if(SEASON3B::IsPress(VK_LBUTTON))
    {
        if(CheckMouseIn(x+PRO_CLOSE_X*ps,y+PRO_CLOSE_Y*ps,HS(PRO_CLOSE_W),HS(PRO_CLOSE_H)))
        {
            RestoreProSnapshot();
            m_bProCloseHandled=true;
            g_pNewUISystem->Hide(SEASON3B::INTERFACE_OPTION);
            PlayBuffer(SOUND_CLICK01);
            return false;
        }

        for(int i=0;i<ProNavCount();++i)
        {
            if(CheckMouseIn(x+ProTabX(i)*ps,y+ProTabY(i)*ps,HS(ProTabWidth()),HS(PRO_NAV_H)))
            {
                SetProTab(ProNavTab(i));
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
        }

        if(m_iProTab==0)
        {
            const float syncY = 498.f;
            if (CheckMouseIn(HX(40.f), HY(syncY), HS(207.f), HS(28.f)))
            {
                m_bLaf0VSync = !m_bLaf0VSync;
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
            bool* values[6]={&m_bCamera3D,&m_bMiniMapEnabled,&m_bServerClock,&m_bFog,&m_bAnisotropy,&m_bLinearFilter};
            for(int i=0;i<6;++i)
            {
                if(CheckMouseIn(HX(i < 3 ? 40.f : 263.f), HY(ProVideoToggleY(i)), HS(207.f), HS(34.f)))
                {
                    *values[i]=!*values[i];
                    if(i==3) FogEnable=m_bFog;
                    PlayBuffer(SOUND_CLICK01);
                    return false;
                }
            }
            if(CheckMouseIn(HX(205.f),HY(ProVideoLanguageY()),HS(250.f),HS(34.f)))
            {
                m_bProLanguageOpen=!m_bProLanguageOpen;
                m_bProResolutionOpen=false;
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
            if(CheckMouseIn(HX(205.f),HY(ProVideoResolutionY()),HS(250.f),HS(34.f)))
            {
                m_bProResolutionOpen=!m_bProResolutionOpen;
                m_bProLanguageOpen=false;
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
            if(CheckMouseIn(HX(205.f),HY(ProVideoFpsY()),HS(250.f),HS(34.f)))
            {
                CycleFpsLimit();
                if (m_iLaf0FpsLimit == 120 && IsVSyncAvailable()) DisableVSync();
                gmProtect->ajust_fps_render=(BYTE)m_iLaf0FpsLimit;
                targetIndexFPS=(m_iLaf0FpsLimit==25)?0:((m_iLaf0FpsLimit==30)?1:((m_iLaf0FpsLimit==60)?2:3));
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
        }
        else if(m_iProTab==1)
        {
            if (gmProtect->LookAndFeel == 4)
            {
                for (int preset = 0; preset < 4; ++preset)
                {
                    if (!CheckMouseIn(HX(PRO_PRESET_X + preset * PRO_PRESET_STEP), HY(PRO_PRESET_Y),
                        HS(PRO_PRESET_WIDTH), HS(PRO_PRESET_HEIGHT)))
                        continue;
                    m_iRenderLevel = preset + 1;
                    m_iLaf0TextureQuality = min(preset, 2);
                    m_iLaf0ViewDistance = preset == 3 ? 2 : (preset > 0 ? 1 : 0);
                    m_RenderShadows = preset >= 2;
                    m_RenderGlow = preset > 0;
                    m_RenderParticles = preset > 0;
                    PlayBuffer(SOUND_CLICK01);
                    return false;
                }
            }
            bool* v[10]={&m_RenderParticles,&m_bSkillEffects,&m_bRenderWings,&m_bRenderCharacters,&m_RenderObjects,&m_RenderEffect,&m_RenderGlow,&m_RenderShadows,&m_bRenderMonstersNPC,&m_bGlobalMessages};
            for(int i=0;i<5;++i)
            {
                const float yy=ProRenderingRowY(i);
                if(CheckMouseIn(HX(34.f),HY(yy-10.f),HS(205.f),HS(42.f))){*v[i]=!*v[i];PlayBuffer(SOUND_CLICK01);return false;}
            }
            for(int i=5;i<10;++i)
            {
                const float yy=ProRenderingRowY(i-5);
                if(CheckMouseIn(HX(258.f),HY(yy-10.f),HS(208.f),HS(42.f))){*v[i]=!*v[i];PlayBuffer(SOUND_CLICK01);return false;}
            }
        }
        else if(m_iProTab==3)
        {
            if (CheckMouseIn(HX(PRO_VOLUME_X), HY(PRO_VOLUME_Y), HS(PRO_VOLUME_W), HS(34.f)))
            {
                const float fraction = ((float)MouseX - HX(PRO_VOLUME_X)) / HS(PRO_VOLUME_W);
                m_iVolumeLevel = max(0, min(10, (int)(fraction * 11.f)));
                SetEffectVolumeLevel(m_iVolumeLevel);
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
            if (CheckMouseIn(HX(PRO_ITEM_GLOW_X), HY(PRO_ITEM_GLOW_Y), HS(246.f), HS(39.f)))
            {
                const float fraction = ((float)MouseX - HX(PRO_ITEM_GLOW_X)) / HS(246.f);
                m_iRenderLevel = max(0, min(4, (int)(fraction * 5.f)));
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
            for (int row = 0; row < 3; ++row)
            {
                if (!CheckMouseIn(HX(40.f), HY(ProGameRowY(row)), HS(425.f), HS(34.f)))
                    continue;
                if (row == 0) SetAutoAttack(!IsAutoAttack());
                else if (row == 1) SetWhisperSound(!IsWhisperSound());
                else SetSlideHelp(!IsSlideHelp());
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
        }
        else
        {
            bool* v[7]={&m_bShowPlayerHP,&m_bShowMonsterHP,&m_bMonsterHPName,&m_bMonsterHPLevel,&m_bRankInfo,&m_bGuildLogoName,&m_bReduceZenVisual};
            for(int i=0;i<4;++i)
            {
                const float yy=184.f+i*78.f;
                if(CheckMouseIn(HX(34.f),HY(yy-10.f),HS(205.f),HS(44.f))){*v[i]=!*v[i];PlayBuffer(SOUND_CLICK01);return false;}
            }
            for(int i=4;i<7;++i)
            {
                const float yy=184.f+(i-4)*78.f;
                if(CheckMouseIn(HX(258.f),HY(yy-10.f),HS(208.f),HS(44.f))){*v[i]=!*v[i];PlayBuffer(SOUND_CLICK01);return false;}
            }
            if(CheckMouseIn(HX(258.f),HY(408.f),HS(208.f),HS(44.f)))
            {
                gmProtect->m_RenderCharacterName=!gmProtect->m_RenderCharacterName;
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
        }

        const float fx[2]={354.f,-35.f}; const float fw=150.f;
        for(int i=0;i<2;++i)
        {
            if(CheckMouseIn(HX(fx[i]),HY(PRO_FOOTER_Y),HS(fw),HS(PRO_FOOTER_H)))
            {
                if(i==0){ApplyLaf0Settings();CaptureProSnapshot();}
                else if(i==1){SetLaf0Profile(1);}
                else {ApplyLaf0Settings();m_bProCloseHandled=true;g_pNewUISystem->Hide(SEASON3B::INTERFACE_OPTION);}
                PlayBuffer(SOUND_CLICK01);
                return false;
            }
        }
    }

    return !CheckMouseIn(x,y,(float)ProPanelWidth(),(float)ProPanelHeight());
#undef HS
#undef HY
#undef HX
}
bool SEASON3B::CNewUIOptionWindow::MatrixMenu(bool input)
{
	const float scale = ProUIScale();
	const float x = (float)m_Pos.x, y = (float)m_Pos.y;
	const bool click = input && SEASON3B::IsPress(VK_LBUTTON);
	const bool held = input && MouseLButton;
	static const ProMenuFonts fonts;
	HFONT body = fonts.body ? fonts.body : g_hFont;
	HFONT bold = fonts.bold ? fonts.bold : g_hFontBold;
	const auto tx = [&](float v) { return x + v * scale; };
	const auto ty = [&](float v) { return y + v * scale; };
	const auto hit = [&](float a, float b, float w, float h)
	{
		return CheckMouseIn(tx(a), ty(b), w * scale, h * scale);
	};
	const auto fill = [&](float a, float b, float w, float h, float r, float g, float blue)
	{
		if (input) return;
		EnableAlphaTest(false);
		glColor4f(r, g, blue, 1.f);
		RenderColor(tx(a), ty(b), w * scale, h * scale);
		EndRenderColor();
		glColor4f(1.f, 1.f, 1.f, 1.f);
	};
	const auto sprite = [&](const MatrixSprite& art, float a, float b, float w, float h)
	{
		if (!input)
			DrawMatrixSprite(art, tx(a), ty(b), w * scale, h * scale);
	};
	const auto text = [&](float a, float b, float w, float h, const char* label, bool accent, bool centered)
	{
		if (input) return;
		g_pRenderText->SetFont(accent ? bold : body);
		g_pRenderText->SetBgColor(0, 0, 0, 0);
		g_pRenderText->SetTextColor(accent ? 255 : 236, accent ? 219 : 230, accent ? 157 : 216, 255);
		g_pRenderText->RenderText((int)tx(a), (int)ty(b), label, (int)(w * scale),
			(int)(h * scale), centered ? RT3_SORT_CENTER : RT3_SORT_LEFT);
	};
	const auto tr = [&](const char* pt, const char* en, const char* es) -> const char*
	{
		return m_iLanguage == 1 ? en : m_iLanguage == 2 ? es : pt;
	};

	if (input)
	{
		if (click && hit(PRO_CLOSE_X, PRO_CLOSE_Y, PRO_CLOSE_W, PRO_CLOSE_H))
		{
			RestoreProSnapshot();
			m_bProCloseHandled = true;
			g_pNewUISystem->Hide(SEASON3B::INTERFACE_OPTION);
			return false;
		}
		if (click && hit(18.f, 8.f, 620.f, 65.f))
		{
			m_bLaf0Dragging = true;
			m_iLaf0DragOffsetX = (int)MouseX - m_Pos.x;
			m_iLaf0DragOffsetY = (int)MouseY - m_Pos.y;
			return false;
		}
		if (m_bLaf0Dragging && held)
		{
			SetPos((int)MouseX - m_iLaf0DragOffsetX, (int)MouseY - m_iLaf0DragOffsetY);
			return false;
		}
		if (!held) m_bLaf0Dragging = false;
	}
	else
	{
		text(40.f, 39.f, 624.f, 40.f, tr("CONFIGURA\307\325ES", "SETTINGS", "CONFIGURACI\323N"), true, true);
	}

	const char* tabLabels[] = {
		tr("Jogo","Game","Juego"), tr("Resolu\347\343o","Resolution","Resoluci\363n"), tr("Gr\341ficos","Graphics","Gr\341ficos"), tr("Outros","Others","Otros")
	};
	for (int i = 0; i < ProNavCount(); ++i)
	{
		if (click && hit(ProTabX(i), ProTabY(i), ProTabWidth(), PRO_NAV_H))
		{
			SetProTab(ProNavTab(i));
			PlayBuffer(SOUND_CLICK01);
			return false;
		}
		const bool selected = m_iProTab == ProNavTab(i) ||
			(m_iProTab == 4 && ProNavTab(i) == 2) || (m_iProTab == 5 && ProNavTab(i) == 1);
		const bool hover = hit(ProTabX(i), ProTabY(i), ProTabWidth(), PRO_NAV_H);
		sprite(selected ? steelSelected : steelButton, ProTabX(i), ProTabY(i), ProTabWidth(), PRO_NAV_H);
		text(ProTabX(i), ProTabY(i), ProTabWidth(), PRO_NAV_H, tabLabels[i], selected || hover, true);
	}

	bool changed = false;
	const auto row = [&](float a, float b, float w)
	{
		if (input) return;
		if (hit(a, b, w, 36.f))
			fill(a, b, w, 36.f, .17f, .15f, .12f);
		fill(a, b + 39.f, w, 1.f, .26f, .225f, .18f);
	};
	const auto toggle = [&](float a, float b, float w, const char* label, bool& value)
	{
		row(a, b, w);
		if (click && hit(a, b, w, 36.f))
		{
			value = !value;
			changed = true;
		}
		text(a + 9.f, b, w - 50.f, 36.f, label, false, false);
		sprite(value ? steelOn : steelOff, a + w - 36.f, b + 3.f, 30.f, 30.f);
	};
	const auto selector = [&](float a, float b, float w, const char* label, const char* value) -> int
	{
		row(a, b, w);
		text(a + 9.f, b, w * .44f, 36.f, label, false, false);
		const float valueLeft = a + w * .47f;
		sprite(steelButton, valueLeft, b, w * .53f - 4.f, 36.f);
		text(valueLeft, b, 29.f, 36.f, "<", true, true);
		text(valueLeft + 29.f, b, w * .53f - 62.f, 36.f, value, true, true);
		text(a + w - 34.f, b, 29.f, 36.f, ">", true, true);
		if (click && hit(valueLeft, b, w * .53f, 36.f))
		{
			changed = true;
			return hit(valueLeft, b, 29.f, 36.f) ? -1 : 1;
		}
		return 0;
	};
	const auto number = [&](float a, float b, float w, const char* label, int& value, int minValue, int maxValue, int step, const char* suffix)
	{
		char display[32];
		sprintf_s(display, "%d%s", value, suffix);
		const int dir = selector(a, b, w, label, display);
		if (dir) value = (std::max)(minValue, (std::min)(maxValue, value + dir * step));
	};
	const auto choice = [&](float a, float b, const char* label, int& value, const char* const* choices, int count)
	{
		value = (std::max)(0, (std::min)(count - 1, value));
		const int dir = selector(a, b, 312.f, label, choices[value]);
		if (dir) value = (value + dir + count) % count;
	};
	const float left = 32.f, right = 360.f, width = 312.f;
	const auto line = [](int i) { return 155.f + i * 44.f; };

	if (m_iProTab == 3)
	{
		toggle(left, line(0), width, tr("Ataque automatico","Auto attack","Ataque automatico"), m_bAutoAttack);
		toggle(right, line(0), width, tr("Som de sussurro","Whisper sound","Sonido de susurro"), m_bWhisperSound);
		toggle(left, line(1), width, tr("Dicas do jogo","Game tips","Ayuda del juego"), m_bSlideHelp);
		toggle(right, line(1), width, tr("Auto Ctrl (PvP)","Auto Ctrl (PvP)","Auto Ctrl (PvP)"), matrixDraft.autoCtrl);
		toggle(left, line(2), width, tr("Auto Potion (F6)","Auto Potion (F6)","Auto Potion (F6)"), matrixDraft.autoPotion);
		number(left, line(4), 640.f, tr("Volume","Volume","Volumen"), m_iVolumeLevel, 0, 10, 1, "");
		number(left, line(5), 640.f, tr("Brilho dos itens","Item glow","Brillo del item"), m_iRenderLevel, 0, 4, 1, "");
	}
	else if (m_iProTab == 0)
	{
		const int direction = selector(left, line(0), 640.f, tr("Resolucao","Resolution","Resolucion"),
			resolutionList.as_string().c_str());
		if (direction && !m_ProResolutions.empty())
		{
			const int count = (int)m_ProResolutions.size();
			resolutionList.SetCurrent((resolutionList.GetCurrent() + direction + count) % count);
		}
		const char* fpsNames[] = { "25", "30", "60", "120", "MAX" };
		static_assert(_countof(fpsNames) == ClientFrameRate::count, "FPS labels");
		int fps = ClientFrameRate::Index(m_iLaf0FpsLimit);
		choice(left, line(1), "FPS", fps, fpsNames, ClientFrameRate::count);
		if (m_iLaf0FpsLimit != 120 && ClientFrameRate::limits[fps] == 120) m_bLaf0VSync = false;
		m_iLaf0FpsLimit = ClientFrameRate::limits[fps];
		const char* languages[] = { "Portugues", "English", "Espanol" };
		choice(right, line(1), tr("Idioma","Language","Idioma"), m_iLanguage, languages, 3);
		toggle(left, line(2), width, "VSync", m_bLaf0VSync);
		toggle(right, line(2), width, tr("Sem bordas","Borderless","Sin bordes"), matrixDraft.borderless);
		toggle(left, line(3), width, tr("Camera 3D (F10)","3D camera (F10)","Camara 3D (F10)"), m_bCamera3D);
		toggle(left, line(4), width, tr("Minimapa","Mini-map","Minimapa"), m_bMiniMapEnabled);
		toggle(right, line(4), width, tr("Hora do servidor","Server clock","Hora del servidor"), m_bServerClock);
		toggle(left, line(5), width, tr("Neblina","Fog","Niebla"), m_bFog);
		toggle(right, line(5), width, tr("Filtro linear","Linear filter","Filtro lineal"), m_bLinearFilter);
		const int anisotropyValues[] = {0, 2, 4, 8, 16};
		const char* anisotropyNames[] = {"OFF", "2x", "4x", "8x", "16x"};
		int anisotropy = 0;
		if (m_bAnisotropy) for (int i = 1; i < 5; ++i)
			if (matrixDraft.maxAnisotropy >= anisotropyValues[i]) anisotropy = i;
		choice(left, line(6), tr("Anisotropia","Anisotropy","Anisotropia"), anisotropy, anisotropyNames, 5);
		m_bAnisotropy = anisotropy != 0;
		if (anisotropy) matrixDraft.maxAnisotropy = anisotropyValues[anisotropy];
		toggle(right, line(6), width, tr("Progresso de entrada","Loading progress","Progreso de entrada"), matrixDraft.loadingProgress);
	}
	else if (m_iProTab == 1)
	{
		toggle(left, line(0), width, tr("Efeitos din\342micos","Dynamic effects","Efectos din\341micos"), m_RenderEffect);
		toggle(right, line(0), width, tr("Efeitos est\341ticos","Static effects","Efectos est\341ticos"), m_RenderParticles);
		toggle(left, line(1), width, tr("Efeitos de skills","Skill effects","Efectos de skills"), m_bSkillEffects);
		toggle(right, line(1), width, tr("Brilho","Glow","Brillo"), m_RenderGlow);
		toggle(left, line(2), width, tr("Armas","Weapons","Armas"), matrixDraft.renderWeapon);
		toggle(right, line(2), width, tr("Asas","Wings","Alas"), m_bRenderWings);
		toggle(left, line(3), width, tr("Equipamentos","Equipment","Equipamiento"), m_RenderEquipment);
		toggle(right, line(3), width, tr("Pets","Pets","Mascotas"), m_RenderPets);
		toggle(left, line(4), width, tr("Terreno","Terrain","Terreno"), m_RenderTerrain);
		toggle(right, line(4), width, tr("Objetos do mapa","Map objects","Objetos del mapa"), m_RenderObjects);
		toggle(left, line(5), width, tr("Jogadores","Players","Jugadores"), m_bRenderCharacters);
		toggle(right, line(5), width, tr("Monstros e NPCs","Monsters and NPCs","Monstruos y NPCs"), m_bRenderMonstersNPC);
		const char* shadows[] = {"OFF", tr("Simples","Simple","Simple"), tr("Completa","Full","Completa")};
		choice(left, line(6), tr("Sombra jogadores","Player shadows","Sombras jugadores"), matrixDraft.playerShadow, shadows, 3);
		toggle(right, line(6), width, tr("Sombra monstros","Monster shadows","Sombras monstruos"), matrixDraft.monsterShadow);
		toggle(left, line(7), width, tr("Clima","Weather","Clima"), m_bWorldWeather);
		toggle(right, line(7), width, tr("Vida ambiente","Ambient life","Vida ambiente"), matrixDraft.ambientLife);
	}
	else if (m_iProTab == 4)
	{
		const int direction = selector(left, line(0), 640.f, tr("Fonte","Font","Fuente"), FONT_FAMILIES[m_iFontFamily]);
		if (direction) m_iFontFamily = (m_iFontFamily + direction + FONT_FAMILY_COUNT) % FONT_FAMILY_COUNT;
		number(left, line(1), width, tr("HUD","HUD","HUD"), m_iScaleHUD, 50, 150, 10, "%");
		number(right, line(1), width, tr("Chat","Chat","Chat"), m_iScaleChat, 50, 150, 10, "%");
		number(left, line(2), width, tr("Minimapa","Mini-map","Minimapa"), m_iScaleMiniMap, 50, 150, 10, "%");
		number(right, line(2), width, tr("Janelas","Windows","Ventanas"), m_iScaleWindows, 50, 150, 10, "%");
		number(left, line(3), width, tr("Tamanho do texto","Text size","Tamano del texto"), m_iScaleTexts, 50, 150, 10, "%");
		toggle(left, line(4), width, tr("Fonte coreana","Korean font","Fuente coreana"), matrixDraft.fontKorean);
		toggle(right, line(4), width, tr("Fonte chinesa","Chinese font","Fuente china"), matrixDraft.fontChinese);
		toggle(left, line(5), width, tr("HP jogadores","Player HP","HP jugadores"), m_bShowPlayerHP);
		toggle(right, line(5), width, tr("HP monstros","Monster HP","HP monstruos"), m_bShowMonsterHP);
		toggle(left, line(6), width, tr("Nome do monstro","Monster name","Nombre monstruo"), m_bMonsterHPName);
		toggle(right, line(6), width, tr("Nivel do monstro","Monster level","Nivel monstruo"), m_bMonsterHPLevel);
	}
	else if (m_iProTab == 2)
	{
		toggle(left, line(0), width, tr("Rank","Rank","Rango"), m_bRankInfo);
		toggle(right, line(0), width, tr("Logo de guild","Guild logo","Logo de guild"), m_bGuildLogoName);
		toggle(left, line(1), width, tr("Reduzir Zen visual","Reduce ground zen","Reducir zen visual"), m_bReduceZenVisual);
		toggle(right, line(1), width, tr("Nomes de jogadores","Player names","Nombres jugadores"), matrixPlayerNames);
		toggle(left, line(2), width, tr("Mensagens globais","Global messages","Mensajes globales"), m_bGlobalMessages);
		toggle(left, line(4), width, tr("Ocultar nivel/reset","Hide level/reset","Ocultar nivel/reset"), matrixDraft.hideLevelReset);
		toggle(right, line(4), width, tr("Ocultar pontos livres","Hide level points","Ocultar puntos libres"), matrixDraft.hideLevelPoint);
		toggle(left, line(5), width, tr("Ocultar pontos status","Hide status points","Ocultar puntos estado"), matrixDraft.hideStatusPoint);
		toggle(right, line(5), width, tr("Ocultar atributos","Hide attributes","Ocultar atributos"), matrixDraft.hideAttributes);
		toggle(left, line(6), width, tr("Salvar estado oculto","Save hidden state","Guardar estado oculto"), matrixDraft.saveDetails);
	}
	else if (m_iProTab == 5)
	{
		const char* quality[] = { tr("Baixa","Low","Baja"), tr("Media","Medium","Media"), tr("Alta","High","Alta") };
		choice(left, line(0), tr("Texturas","Textures","Texturas"), m_iLaf0TextureQuality, quality, 3);
		choice(right, line(0), tr("Distancia","View distance","Distancia"), m_iLaf0ViewDistance, quality, 3);
		toggle(left, line(1), width, tr("Economia RAM","Memory saving","Ahorro RAM"), matrixDraft.reduceMemory);
		toggle(right, line(1), width, tr("Dia e noite","Day and night","Dia y noche"), m_bWorldTimeOfDay);
		const char* presets[] = {tr("Desempenho","Performance","Rendimiento"),tr("Equilibrado","Balanced","Equilibrado"),tr("Qualidade","Quality","Calidad")};
		for (int i = 0; i < 3; ++i)
		{
			const float bx = 32.f + i * 215.f;
			sprite(hit(bx, line(3), 205.f, 43.f) ? steelSelected : steelButton, bx, line(3), 205.f, 43.f);
			text(bx,line(3),205.f,43.f,presets[i],true,true);
			if (click && hit(bx,line(3),205.f,43.f))
			{
				SetLaf0Profile(i);
				matrixDraft.renderWeapon = i != 0;
				matrixDraft.playerShadow = i == 0 ? 0 : (i == 1 ? 1 : 2);
				matrixDraft.monsterShadow = i != 0;
				matrixDraft.ambientLife = i != 0;
				changed = true;
			}
		}
	}

	// Extra pages stay within Graphics and Others; the original four main
	// Matrix categories retain their positions.
	if (m_iProTab == 1 || m_iProTab == 5 || m_iProTab == 2 || m_iProTab == 4)
	{
		const bool graphics = m_iProTab == 1 || m_iProTab == 5;
		const bool extra = m_iProTab == 4 || m_iProTab == 5;
		const char* pageLabel = extra ? tr("< Voltar","< Back","< Volver") :
			(graphics ? tr("Avancado >","Advanced >","Avanzado >") : tr("Interface >","Interface >","Interfaz >"));
		sprite(hit(490.f, 509.f, 182.f, 24.f) ? steelSelected : steelButton, 490.f, 509.f, 182.f, 24.f);
		text(490.f, 509.f, 182.f, 24.f, pageLabel, true, true);
		if (click && hit(490.f, 509.f, 182.f, 24.f))
		{
			m_iProTab = graphics ? (extra ? 1 : 5) : (extra ? 2 : 4);
			PlayBuffer(SOUND_CLICK01);
			return false;
		}
	}

	const float footerX[] = { 32.f, 277.f, 522.f };
	const char* footer[] = {tr("Restaurar","Restore","Restaurar"),tr("Aplicar","Apply","Aplicar"),"OK"};
	for (int i = 0; i < 3; ++i)
	{
		sprite(hit(footerX[i], 545.f, 150.f, 40.f) ? steelSelected : steelButton, footerX[i], 545.f, 150.f, 40.f);
		text(footerX[i], 545.f, 150.f, 40.f, footer[i], true, true);
		if (click && hit(footerX[i], 545.f, 150.f, 40.f))
		{
			if (i == 0)
			{
				SetLaf0Profile(1);
				matrixDraft = Look2Matrix::Settings();
				matrixPlayerNames = true;
			}
			else
			{
				const bool languageChanged = m_iLanguage != m_iSnapLanguage;
				const bool volumeChanged = m_iVolumeLevel != m_iSnapVolumeLevel;
				change_resolution();
				ApplyLaf0Settings();
				if (volumeChanged)
					SetEffectVolumeLevel(m_iVolumeLevel);
				if (languageChanged)
					ReloadRuntimeLanguage();
				CaptureProSnapshot();
				if (i == 2)
				{
					m_bProCloseHandled = true;
					g_pNewUISystem->Hide(SEASON3B::INTERFACE_OPTION);
				}
			}
			PlayBuffer(SOUND_CLICK01);
			return false;
		}
	}
	if (changed)
		PlayBuffer(SOUND_CLICK01);
	if (!input)
		g_pRenderText->SetFont(g_hFont);
	return !hit(0, 0, PRO_BASE_W, PRO_FRAME_H);
}

void SEASON3B::CNewUIOptionWindow::RenderLaf0Contents()
{
	RenderProTabContents();
}

void SEASON3B::CNewUIOptionWindow::RenderProTabContents()
{
    if (Look2Matrix::Active()) { MatrixMenu(false); return; }
    const float ps=ProUIScale();
    const bool look4 = gmProtect->LookAndFeel == 4;
    static const ProMenuFonts menuFonts;
    const HFONT bodyFont = menuFonts.body ? menuFonts.body : g_hFont;
    const HFONT boldFont = menuFonts.bold ? menuFonts.bold : g_hFontBold;
    const HFONT titleFont = menuFonts.title ? menuFonts.title : boldFont;
    const int x=m_Pos.x,y=m_Pos.y; char value[128];
	EnableAlphaTest();
	glColor4f(1.f,1.f,1.f,1.f);
#define RX(v) (x+(int)(ProContentX(v)*ps+0.5f))
#define RY(v) (y+(int)(ProContentY(v)*ps+0.5f))
#define RS(v) ((int)((v)*ps+0.5f))
#define TR(pt,en,es) ((m_iLanguage==1)?(en):((m_iLanguage==2)?(es):(pt)))
#define LABEL(xx,yy,txt,w) do{g_pRenderText->SetFont(bodyFont);g_pRenderText->SetTextColor(232,230,223,255);g_pRenderText->RenderText(RX(xx),RY(yy),txt,RS(w),0,RT3_SORT_LEFT);}while(0)
#define VALUE(xx,yy,txt,w) do{g_pRenderText->SetFont(look4?bodyFont:boldFont);g_pRenderText->SetTextColor(look4?225:250,look4?232:224,look4?242:184,255);g_pRenderText->RenderText(RX(xx),RY(yy),txt,RS(w),0,RT3_SORT_CENTER);}while(0)
#define SWITCH(xx,yy,v) do { RenderImageF(IMAGE_OPTION_BTN_CHECK,(float)RX(xx),(float)RY(yy),(float)RS(25),(float)RS(25),0.f,(v)?0.f:15.f,15.f,15.f); } while (0)
#define DROP(xx,yy,w) do{RenderTable((float)RX(xx),(float)RY(yy),(float)RS(w),(float)RS(34));g_pRenderText->SetTextColor(180,180,180,255);g_pRenderText->RenderText(RX((xx)+(w)-24),RY((yy)+10),"v",RS(16),0,RT3_SORT_CENTER);}while(0)
#define SECTION(xx,yy,txt,w) do{g_pRenderText->SetFont(boldFont);g_pRenderText->SetTextColor(245,205,104,255);g_pRenderText->RenderText(RX(xx),RY(yy),txt,RS(look4?230:150),0,RT3_SORT_LEFT);EnableAlphaTest();glColor4f(0.70f,0.50f,0.24f,0.80f);RenderColor((float)RX((xx)+(look4?235:105)),(float)RY((yy)+8),(float)RS((w)-(look4?235:105)),1.0f,0.0,false,true);EndRenderColor();glColor4f(1.f,1.f,1.f,1.f);}while(0)

    const char* look4Tabs[] = {
        TR("Jogo","Game","Juego"), TR("Resolucao","Resolution","Resolucion"),
        TR("Graficos","Graphics","Graficos"), TR("Outros","Others","Otros")
    };

    g_pRenderText->SetBgColor(0,0,0,0);g_pRenderText->SetFont(titleFont);
    g_pRenderText->SetTextColor(look4?235:239,look4?229:207,look4?215:139,255);
    g_pRenderText->RenderText(x+(int)(36*ps),y+(int)(29*ps),TR("Configurações","Settings","Configuracion"),RS(PRO_BASE_W-72.f),0,RT3_SORT_CENTER);
    for(int i=0;i<ProNavCount();++i) {
        const bool selected = ProNavTab(i)==m_iProTab;
        g_pRenderText->SetFont(selected?boldFont:bodyFont);
        g_pRenderText->SetTextColor(selected?248:190,selected?248:192,selected?248:197,255);
        const char* label = look4Tabs[i];
        g_pRenderText->RenderText(x+(int)(ProTabX(i)*ps),y+(int)(ProTabY(i)*ps),label,RS(ProTabWidth()),RS(PRO_NAV_H),RT3_SORT_CENTER);
    }
    if(m_iProTab==0)
    {
        static const char* lang[3]={"PORTUGUES (BR)","ENGLISH","ESPANOL"};
        const char* imageOptions[] = {
            TR("Camera 3D","3D Camera","Camara 3D"), TR("Minimapa","Mini-map","Minimapa"),
            TR("Hora do servidor","Server time","Hora del servidor"), TR("Neblina","Fog","Niebla"),
            TR("Anisotropia","Anisotropy","Anisotropia"), TR("Filtro linear","Linear filter","Filtro lineal")
        };
        const bool imageEnabled[] = { m_bCamera3D, m_bMiniMapEnabled, m_bServerClock,
            m_bFog, m_bAnisotropy, m_bLinearFilter };
        SECTION(38,318,TR("Imagem","Image","Imagen"),420);
        for (int row = 0; row < 6; ++row)
        {
            const float xx = row < 3 ? 40.f : 263.f;
            const float yy = ProVideoToggleY(row);
            RenderColor((float)RX(xx), (float)RY(yy), (float)RS(207.f), (float)RS(33.f), 0.45f, 1, true);
            EndRenderColor();
            EnableAlphaTest();
            LABEL(xx+8.f,yy+8.f,imageOptions[row],158);
            SWITCH(xx+176.f,yy+3.f,imageEnabled[row]);
        }

        g_pRenderText->SetFont(boldFont); g_pRenderText->SetTextColor(245,205,104,255);
        g_pRenderText->RenderText(RX(45),RY(ProVideoLanguageY()+9.f),TR("Idioma","Language","Idioma"),RS(145),0,RT3_SORT_LEFT);
        DROP(205,ProVideoLanguageY(),250); VALUE(211,ProVideoLanguageY()+11.f,lang[m_iLanguage],230);

        g_pRenderText->SetFont(boldFont); g_pRenderText->SetTextColor(245,205,104,255);
        g_pRenderText->RenderText(RX(45),RY(ProVideoResolutionY()+9.f),TR("Resolucao","Resolution","Resolucion"),RS(155),0,RT3_SORT_LEFT);
        DROP(205,ProVideoResolutionY(),250); VALUE(211,ProVideoResolutionY()+11.f,resolutionList.as_string().c_str(),230);

        g_pRenderText->SetFont(boldFont); g_pRenderText->SetTextColor(245,205,104,255);
        g_pRenderText->RenderText(RX(45),RY(ProVideoFpsY()+9.f),"FPS",RS(145),0,RT3_SORT_LEFT);
        if(m_iLaf0FpsLimit==240) sprintf_s(value,"MAX FPS"); else sprintf_s(value,"%d FPS",m_iLaf0FpsLimit);
        DROP(205,ProVideoFpsY(),250); VALUE(211,ProVideoFpsY()+11.f,value,230);
        const float syncY = 498.f;
        LABEL(48,syncY+5.f,"VSync",158); SWITCH(216,syncY,m_bLaf0VSync);

        if(m_bProLanguageOpen)
        {
			EnableAlphaTest();
			RenderColor((float)RX(199),(float)RY(ProVideoLanguageY()+30.f),(float)RS(262),(float)RS(84),0.98f,1,true);
			EndRenderColor();
			glColor4f(1.f,1.f,1.f,1.f);
            for(int i=0;i<3;++i)
            {
                bool over=CheckMouseIn((float)RX(205),(float)RY(ProVideoLanguageY()+34.f+i*26.f),RS(250),RS(26));
				RenderBitmap(over?BITMAP_SETTINGSPRO_BUTTON_HOVER:BITMAP_SETTINGSPRO_BUTTON,(float)RX(205),(float)RY(ProVideoLanguageY()+34.f+i*26.f),(float)RS(250),(float)RS(26),0,0,140.0f/256.0f,40.0f/64.0f,true,true,0);
                VALUE(211,ProVideoLanguageY()+41.f+i*26.f,lang[i],230);
            }
        }
        if(m_bProResolutionOpen)
        {
            int vis=(int)m_ProResolutions.size();if(vis>3)vis=3;
            int first=resolutionList.GetCurrent()-1;if(first<0)first=0;int mf=(int)m_ProResolutions.size()-vis;if(first>mf)first=mf;if(first<0)first=0;
			EnableAlphaTest();
			RenderColor((float)RX(199),(float)RY(ProVideoResolutionY()+30.f),(float)RS(262),(float)RS(vis>0?(vis*24+6):6),0.98f,1,true);
			EndRenderColor();
			glColor4f(1.f,1.f,1.f,1.f);
            for(int i=0;i<vis;++i)
            {
                bool over=CheckMouseIn((float)RX(205),(float)RY(ProVideoResolutionY()+34.f+i*24.f),RS(250),RS(24));
				RenderBitmap(over?BITMAP_SETTINGSPRO_BUTTON_HOVER:BITMAP_SETTINGSPRO_BUTTON,(float)RX(205),(float)RY(ProVideoResolutionY()+34.f+i*24.f),(float)RS(250),(float)RS(24),0,0,140.0f/256.0f,40.0f/64.0f,true,true,0);
                VALUE(211,ProVideoResolutionY()+40.f+i*24.f,m_ProResolutions[first+i].c_str(),230);
            }
        }
    }
    else if(m_iProTab==1)
    {
        SECTION(38,190,TR("Efeitos","Effects","Efectos"),420);
        SECTION(38,370,TR("Cenario e personagens","World and characters","Escenario y personajes"),420);
        const char* n[10]={TR("Efeitos estaticos","Static effects","Efectos estaticos"),TR("Habilidades","Skills","Habilidades"),TR("Asas","Wings","Alas"),TR("Jogadores","Players","Jugadores"),TR("Objetos do mapa","Map objects","Objetos del mapa"),TR("Efeitos dinamicos","Dynamic effects","Efectos dinamicos"),TR("Brilho","Glow","Brillo"),TR("Sombras","Shadows","Sombras"),TR("Monstros e NPCs","Monsters and NPCs","Monstruos y NPCs"),TR("Mensagens globais","Global messages","Mensajes globales")};
        bool v[10]={m_RenderParticles,m_bSkillEffects,m_bRenderWings,m_bRenderCharacters,m_RenderObjects,m_RenderEffect,m_RenderGlow,m_RenderShadows,m_bRenderMonstersNPC,m_bGlobalMessages};
        for(int i=0;i<5;++i){const float yy=ProRenderingRowY(i); LABEL(42,yy,n[i],158); SWITCH(208,yy-8,v[i]);}
        for(int i=5;i<10;++i){const float yy=ProRenderingRowY(i-5); LABEL(266,yy,n[i],160); SWITCH(438,yy-8,v[i]);}
        if (gmProtect->LookAndFeel == 4)
        {
            const char* levels[] = { TR("Baixo","Low","Bajo"), TR("Medio","Medium","Medio"),
                TR("Alto","High","Alto"), "Ultra" };
            for (int preset = 0; preset < 4; ++preset)
            {
                const float bx = PRO_PRESET_X + preset * PRO_PRESET_STEP;
                const bool active = m_iRenderLevel == preset + 1 && m_iLaf0TextureQuality == min(preset,2)
                    && m_RenderShadows == (preset >= 2);
                RenderLook4SettingsButton((float)RX(bx),(float)RY(PRO_PRESET_Y),
                    (float)RS(PRO_PRESET_WIDTH),(float)RS(PRO_PRESET_HEIGHT),active);
                VALUE(bx,PRO_PRESET_Y+10.f,levels[preset],PRO_PRESET_WIDTH);
            }
        }
    }
    else if (m_iProTab==3)
    {
        const char* gameOptions[] = {
            TR("Ataque automatico","Automatic Attack","Ataque automatico"),
            TR("Som de sussurro","Whisper Sound","Sonido de susurro"),
            TR("Dicas do jogo","Slide Help","Ayuda del juego")
        };
        const bool gameEnabled[] = { IsAutoAttack(), IsWhisperSound(), IsSlideHelp() };
        for (int row = 0; row < 3; ++row)
        {
            const float rowY = ProGameRowY(row);
            RenderTable((float)RX(40.f), (float)RY(rowY), (float)RS(425.f), (float)RS(30.f));
            LABEL(50,rowY+8.f,gameOptions[row],345);
            SWITCH(430,rowY+3.f,gameEnabled[row]);
        }
        SECTION(38,304,TR("VOLUME","VOLUME","VOLUMEN"),420);
        const float volumeWidth = (float)RS(PRO_VOLUME_W);
        const float volumeHeight = (float)RS(30.f);
        RenderImageF(IMAGE_OPTION_VOLUME_BACK, (float)RX(PRO_VOLUME_X), (float)RY(PRO_VOLUME_Y),
            volumeWidth, volumeHeight, 0.f, 0.f, 124.f, 16.f);
        if (m_iVolumeLevel > 0)
        {
            const float fraction = m_iVolumeLevel / 10.f;
            RenderImageF(IMAGE_OPTION_VOLUME_COLOR, (float)RX(PRO_VOLUME_X), (float)RY(PRO_VOLUME_Y),
                volumeWidth * fraction, volumeHeight, 0.f, 0.f, 124.f * fraction, 16.f);
        }
        SECTION(38,395,TR("BRILHO DO ITEM","ITEM GLOW","BRILLO DEL ITEM"),420);
        RenderImageF(IMAGE_OPTION_EFFECT_BACK, (float)RX(PRO_ITEM_GLOW_X), (float)RY(PRO_ITEM_GLOW_Y),
            (float)RS(246.f), (float)RS(39.f), 0.f, 0.f, 141.f, 29.f);
        const float effectFraction = (m_iRenderLevel + 1) / 5.f;
        RenderImageF(IMAGE_OPTION_EFFECT_COLOR, (float)RX(PRO_ITEM_GLOW_X), (float)RY(PRO_ITEM_GLOW_Y),
            (float)RS(246.f) * effectFraction, (float)RS(39.f), 0.f, 0.f, 141.f * effectFraction, 29.f);
    }
    else
    {
        SECTION(38,145,TR("OUTRAS OPCOES","OTHER OPTIONS","OTRAS OPCIONES"),420);
        const char* left[4]={TR("HP dos jogadores","PLAYER HP","HP DE JUGADORES"),TR("HP dos monstros","MONSTER HP","HP DE MONSTRUOS"),TR("Nome do monstro","MONSTER NAME","NOMBRE DEL MONSTRUO"),TR("Nível do monstro","MONSTER LEVEL","NIVEL DEL MONSTRUO")};
        bool lv[4]={m_bShowPlayerHP,m_bShowMonsterHP,m_bMonsterHPName,m_bMonsterHPLevel};
        for(int i=0;i<4;++i){const float yy=184.f+i*78.f; LABEL(42,yy,left[i],158); SWITCH(208,yy-8,lv[i]);}
        const char* right[4]={TR("Rank","RANK","RANK"),TR("Logo da guild","GUILD LOGO","LOGO DE GUILD"),TR("Zen no chão","GROUND ZEN","ZEN DEL SUELO"),TR("Nomes","PLAYER NAMES","NOMBRES")};
        bool rv[4]={m_bRankInfo,m_bGuildLogoName,m_bReduceZenVisual,gmProtect->m_RenderCharacterName!=0};
        for(int i=0;i<4;++i){const float yy=184.f+i*78.f; LABEL(266,yy,right[i],160); SWITCH(438,yy-8,rv[i]);}
    }

    const float fx[2]={354.f,-35.f}; const float fw=150.f;
    const char* ft[2]={TR("Aplicar","Apply","Aplicar"),TR("Restaurar","Restore","Restaurar")};
    for(int i=0;i<2;++i)
    {
        bool over=CheckMouseIn((float)RX(fx[i]),(float)RY(PRO_FOOTER_Y),RS(fw),RS(PRO_FOOTER_H));
		g_pRenderText->SetFont(boldFont);
        g_pRenderText->SetTextColor(over?255:250,over?239:224,over?205:184,255);
		g_pRenderText->RenderText(RX(fx[i]),RY(PRO_FOOTER_Y+(look4?0:14)),ft[i],RS(fw),look4?RS(PRO_FOOTER_H):0,RT3_SORT_CENTER);
    }

    g_pRenderText->SetFont(g_hFont);

#undef SECTION
#undef DROP
#undef SWITCH
#undef VALUE
#undef LABEL
#undef TR
#undef RS
#undef RY
#undef RX
}
void SEASON3B::CNewUIOptionWindow::RenderLaf0Buttons()
{
	// Controles desenhados diretamente pela aba ativa.
}

void SEASON3B::CNewUIOptionWindow::SetLaf0Profile(int profile)
{
	m_iLaf0Profile = profile;

	if (profile == 0) // desempenho
	{
		m_RenderEffect = false;
		m_RenderShadows = false;
		m_RenderPets = false;
		m_RenderGlow = false;
		m_RenderEquipment = false;
		m_RenderTerrain = true;
		m_RenderObjects = false;
		m_RenderParticles = false;
		m_iRenderLevel = 0;
		m_bLaf0VSync = false;
		m_iLaf0ViewDistance = 0;
		m_iLaf0TextureQuality = 0;
	}
	else if (profile == 2) // qualidade
	{
		m_RenderEffect = true;
		m_RenderShadows = true;
		m_RenderPets = true;
		m_RenderGlow = true;
		m_RenderEquipment = true;
		m_RenderTerrain = true;
		m_RenderObjects = true;
		m_RenderParticles = true;
		m_iRenderLevel = 4;
		m_bLaf0VSync = (m_iLaf0FpsLimit <= 60);
		m_iLaf0ViewDistance = 2;
		m_iLaf0TextureQuality = 2;
	}
	else // PADRAO
	{
		m_RenderEffect = true;
		m_RenderShadows = true;
		m_RenderPets = true;
		m_RenderGlow = true;
		m_RenderEquipment = true;
		m_RenderTerrain = true;
		m_RenderObjects = true;
		m_RenderParticles = true;
		m_iRenderLevel = 4;
		m_bLaf0VSync = false;
		m_iLaf0ViewDistance = 1;
		m_iLaf0TextureQuality = 2;
		m_iScaleHUD = 100;
		m_iScaleChat = 100;
		m_iScaleMiniMap = 100;
		m_iScaleWindows = 100;
		m_iScaleButtons = 100;
		m_iScaleTexts = 100;
		m_bItemRGB = false;
		m_bItemRGBSelecting = false;
		m_iItemRGBTargetType = -1;
		m_iItemColorR = 255;
		m_iItemColorG = 255;
		m_iItemColorB = 255;
		m_iFontFamily = 0;
		m_bAutoAttack = true;
		m_bWhisperSound = false;
		m_bSlideHelp = true;
		m_bShowMonsterHP = true;
		m_bShowPlayerHP = true;
		m_bCamera3D = true;
		m_bMiniMapEnabled=true; m_bServerClock=true; m_bFog=true; m_bAnisotropy=true; m_bLinearFilter=true;
		m_bSkillEffects=true; m_bRenderMonstersNPC=true; m_bRenderCharacters=true; m_bRenderWings=true; m_bGlobalMessages=true;
		m_bMonsterHPName=true; m_bMonsterHPLevel=true; m_bRankInfo=true; m_bGuildLogoName=true; m_bReduceZenVisual=false; FogEnable=true;
		m_iVolumeLevel = 5;

		gwinhandle->SetFontSize(13);
		gwinhandle->SetFontFamily(FONT_FAMILIES[m_iFontFamily]);
		SetEffectVolumeLevel(m_iVolumeLevel);
	}

	// Profiles/default preview immediately; Apply/OK is still responsible for persistence.
	gmProtect->ajust_fps_render = (BYTE)m_iLaf0FpsLimit;
	targetIndexFPS = (m_iLaf0FpsLimit == 25) ? 0 : ((m_iLaf0FpsLimit == 30) ? 1 : ((m_iLaf0FpsLimit == 60) ? 2 : 3));
	g_bVSyncEnabled = m_bLaf0VSync ? TRUE : FALSE;
	if (IsVSyncAvailable())
	{
		if (m_bLaf0VSync) EnableVSync();
		else DisableVSync();
	}
}

void SEASON3B::CNewUIOptionWindow::ApplyLaf0Settings()
{
	const auto writeOption = [](const char* section, const char* key, const char* value)
	{
		if (Look2Matrix::Active())
		{
			char previous[128];
			GetPrivateProfileStringA(section, key, "", previous, sizeof(previous), ".\\config.ini");
			if (strcmp(previous, value) == 0)
				return;
		}
		WritePrivateProfileStringA(section, key, value, ".\\config.ini");
	};
	if (Look2Matrix::Active())
	{
		const bool borderChanged = Look2Matrix::Current().borderless != matrixDraft.borderless;
		const bool fontChanged = Look2Matrix::Current().fontChinese != matrixDraft.fontChinese ||
			Look2Matrix::Current().fontKorean != matrixDraft.fontKorean;
		Look2Matrix::Save(matrixDraft);
		m_RenderShadows = matrixDraft.playerShadow || matrixDraft.monsterShadow;
		gmProtect->m_RenderCharacterName = matrixPlayerNames;
		writeOption("MatrixLook2", "PlayerNames", matrixPlayerNames ? "1" : "0");
		CtrlToggle = matrixDraft.autoCtrl;
		gAutoPotion.SetEnabled(matrixDraft.autoPotion);
		if (borderChanged) ApplyLook2Borderless(matrixDraft.borderless);
		if (matrixDraft.reduceMemory && !matrixSnapshot.reduceMemory) SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
		if (fontChanged) OpenFont();
	}
	int scaledFontSize=(13*m_iScaleTexts+50)/100;
	if(scaledFontSize<8) scaledFontSize=8;
	if(scaledFontSize>24) scaledFontSize=24;
	gwinhandle->SetFontSize(scaledFontSize);
	if (!Look2Matrix::Active() || m_iFontFamily != m_iSnapFontFamily)
		gwinhandle->SetFontFamily(FONT_FAMILIES[m_iFontFamily]);

	writeOption("AntiLag", "RenderEffect", m_RenderEffect ? "1" : "0");
	writeOption("AntiLag", "RenderShadows", m_RenderShadows ? "1" : "0");
	writeOption("AntiLag", "RenderPets", m_RenderPets ? "1" : "0");
	writeOption("AntiLag", "RenderGlow", m_RenderGlow ? "1" : "0");
	writeOption("AntiLag", "RenderEquipment", m_RenderEquipment ? "1" : "0");
	writeOption("AntiLag", "RenderTerrain", m_RenderTerrain ? "1" : "0");
	writeOption("AntiLag", "RenderObjects", m_RenderObjects ? "1" : "0");
	writeOption("AntiLag", "RenderParticles", m_RenderParticles ? "1" : "0");
	writeOption("Gameplay", "ShowMonsterHP", m_bShowMonsterHP ? "1" : "0");
	writeOption("Gameplay", "ShowPlayerHP", m_bShowPlayerHP ? "1" : "0");
	writeOption("Common","Camera3D",m_bCamera3D?"1":"0");
	if (CameraFactorPtr->IsEnable() != m_bCamera3D)
	{
		CameraFactorPtr->Toggle();
	}
	writeOption("Common","MiniMap",m_bMiniMapEnabled?"1":"0");
	writeOption("Common","ServerClock",m_bServerClock?"1":"0");
	writeOption("Common","Fog",m_bFog?"1":"0");
	writeOption("Common","Anisotropy",m_bAnisotropy?"1":"0");
	writeOption("Common","LinearFilter",m_bLinearFilter?"1":"0");
	writeOption("AntiLag","SkillEffects",m_bSkillEffects?"1":"0");
	writeOption("AntiLag","RenderMonstersNPC",m_bRenderMonstersNPC?"1":"0");
	writeOption("AntiLag","RenderCharacters",m_bRenderCharacters?"1":"0");
	writeOption("AntiLag","RenderWings",m_bRenderWings?"1":"0");
	writeOption("AntiLag","GlobalMessages",m_bGlobalMessages?"1":"0");
	writeOption("Options","MonsterHPName",m_bMonsterHPName?"1":"0");
	writeOption("Options","MonsterHPLevel",m_bMonsterHPLevel?"1":"0");
	writeOption("Options","RankInfo",m_bRankInfo?"1":"0");
	writeOption("Options","GuildLogoName",m_bGuildLogoName?"1":"0");
	writeOption("Options","ReduceZenVisual",m_bReduceZenVisual?"1":"0");
	FogEnable=m_bFog;
	writeOption("WorldVisual", "Weather", m_bWorldWeather ? "1" : "0");
	writeOption("WorldVisual", "TimeOfDay", m_bWorldTimeOfDay ? "1" : "0");
	RefreshServerWeatherVisuals();
	char uiScaleBuf[16];
	sprintf_s(uiScaleBuf,"%d",m_iScaleHUD); writeOption("Interface","ScaleHUD",uiScaleBuf);
	sprintf_s(uiScaleBuf,"%d",m_iScaleChat); writeOption("Interface","ScaleChat",uiScaleBuf);
	sprintf_s(uiScaleBuf,"%d",m_iScaleMiniMap); writeOption("Interface","ScaleMiniMap",uiScaleBuf);
	sprintf_s(uiScaleBuf,"%d",m_iScaleWindows); writeOption("Interface","ScaleWindows",uiScaleBuf);
	sprintf_s(uiScaleBuf,"%d",100); writeOption("Interface","ScaleButtons",uiScaleBuf);
	sprintf_s(uiScaleBuf,"%d",m_iScaleTexts); writeOption("Interface","ScaleTexts",uiScaleBuf);
	writeOption("ItemRGB", "Enabled", (m_bItemRGB && m_iItemRGBTargetType >= 0) ? "1" : "0");
	sprintf_s(uiScaleBuf,"%d",m_iItemRGBTargetType); writeOption("ItemRGB","TargetType",uiScaleBuf);
	sprintf_s(uiScaleBuf,"%d",m_iItemColorR); writeOption("ItemRGB","R",uiScaleBuf);
	sprintf_s(uiScaleBuf,"%d",m_iItemColorG); writeOption("ItemRGB","G",uiScaleBuf);
	sprintf_s(uiScaleBuf,"%d",m_iItemColorB); writeOption("ItemRGB","B",uiScaleBuf);

	char value[16];
	sprintf_s(value, "%d", m_iLaf0FpsLimit);
	writeOption("Renderer", "FrameLimit", value);
	writeOption("Renderer", "VSync", m_bLaf0VSync ? "1" : "0");
	sprintf_s(value, "%d", m_iLaf0ViewDistance);
	writeOption("AntiLag", "ViewDistance", value);
	sprintf_s(value, "%d", m_iLaf0TextureQuality);
	writeOption("Renderer", "TextureQuality", value);
	sprintf_s(value, "%d", m_iRenderLevel);
	writeOption("Renderer", "RenderLevel", value);

	gmProtect->ajust_fps_render = (BYTE)m_iLaf0FpsLimit;
	targetIndexFPS = (m_iLaf0FpsLimit == 25) ? 0 : ((m_iLaf0FpsLimit == 30) ? 1 : ((m_iLaf0FpsLimit == 60) ? 2 : 3));
	g_bVSyncEnabled = m_bLaf0VSync ? TRUE : FALSE;
	if (IsVSyncAvailable() && (!Look2Matrix::Active() || m_bLaf0VSync != m_bSnapVSync))
	{
		if (m_bLaf0VSync)
			EnableVSync();
		else
			DisableVSync();
	}

	writeOption("Font", "Family", FONT_FAMILIES[m_iFontFamily]);

	static const char* LANG_CODE[3] = { "Por", "Eng", "Spn" };
	g_strSelectedML = LANG_CODE[m_iLanguage];
	HKEY hLanguageKey;
	DWORD languageDisposition;
	if (RegCreateKeyExA(HKEY_CURRENT_USER, "SOFTWARE\\Webzen\\Mu2\\Config", 0, NULL, 0,
		KEY_WRITE, NULL, &hLanguageKey, &languageDisposition) == ERROR_SUCCESS)
	{
		const char* selectedLanguage = LANG_CODE[m_iLanguage];
		RegSetValueExA(hLanguageKey, "LangSelection", 0, REG_SZ,
			(const BYTE*)selectedLanguage, (DWORD)strlen(selectedLanguage) + 1);
		RegCloseKey(hLanguageKey);
	}

	leaf::CRegKey volumeKey;
	volumeKey.SetKey(leaf::CRegKey::_HKEY_CURRENT_USER, "SOFTWARE\\Webzen\\Mu2\\Config");
	volumeKey.WriteDword("VolumeLevel", (DWORD)m_iVolumeLevel);

	SaveOptions();
}

void SEASON3B::CNewUIOptionWindow::ReloadRuntimeLanguage()
{
	// The custom INI text bank can always be reloaded safely.
	gTextClien.Load();

	// Portuguese, English and Spanish share the same 1252 code page in this client,
	// but rebuilding CMultiLanguage also updates GetLanguage() immediately.
	if (pMultiLanguage != NULL)
	{
		delete pMultiLanguage;
		pMultiLanguage = NULL;
	}
	pMultiLanguage = new CMultiLanguage(g_strSelectedML);

	if (g_pNewUISystem != NULL && g_pNewUISystem->GetUI_NewItemTooltip() != NULL)
		g_pNewUISystem->GetUI_NewItemTooltip()->OpenFileTooltip();

    // Validate both text banks before replacing active UI labels.
    const std::string textFolder = "Data\\Local\\" + g_strSelectedML + "\\";
    CGlobalText coreTexts, extraTexts;
    if (coreTexts.Load(textFolder + "Text.bmd", CGlobalText::LD_USA_CANADA_TEXTS | CGlobalText::LD_FOREIGN_TEXTS) &&
        extraTexts.Load(textFolder + "GlobalText.bmd", CGlobalText::LD_USA_CANADA_TEXTS | CGlobalText::LD_FOREIGN_TEXTS))
    {
        GlobalText.Swap(coreTexts);
        TextGlobal.Swap(extraTexts);
    }

    // These catalogs were formerly refreshed only at client startup.
    // Run only on a language change, never inside the render/update loop.
    if (SceneFlag == MAIN_SCENE)
    {
        const std::string folder = "Data\\Local\\" + g_strSelectedML + "\\";
        ReloadLocalizedSkillNames((folder + "Skill.bmd").c_str());
        ReloadLocalizedMonsterNames((folder + "NpcName.txt").c_str());
        SEASON3B::CMoveCommandData::ReloadNames(folder + "Movereq.bmd");
        g_csQuest.ReloadQuestNames((folder + "Quest.bmd").c_str());
        g_QuestMng.ReloadLanguageWords();
        if (g_pNPCDialogue) g_pNPCDialogue->ReloadLanguage();
        g_SocketItemMgr.ReloadOptionNames((folder + "SocketItem.bmd").c_str());
        g_csItemOption.ReloadSetNames((folder + "ItemSetOption.bmd").c_str());
        if (g_BuffSystem) TheBuffInfo().ReloadLanguage();
        if (g_pUIJewelHarmonyinfo) g_pUIJewelHarmonyinfo->ReloadOptionNames((folder + "JewelOfHarmonyOption.bmd").c_str());
        if (g_pSlideHelpMgr) g_pSlideHelpMgr->ReloadLanguage((folder + "Slide.bmd").c_str());
        std::vector<BYTE> dialog;
        if (ReadLocalizedTable((folder + "Dialog.bmd").c_str(), dialog, MAX_DIALOG, sizeof(DIALOG_SCRIPT)))
            memcpy(g_DialogScript, dialog.data(), dialog.size());
        std::vector<BYTE> masterTooltip;
        if (g_pMasterSkillTree && ReadLocalizedTable((folder + "MasterSkillTooltip.bmd").c_str(),
            masterTooltip, MAX_MASTER_SKILL_DATA, sizeof(MASTER_SKILL_TOOLTIP), 0x2BC1))
            g_pMasterSkillTree->OpenMasterSkillTooltip((folder + "MasterSkillTooltip.bmd").c_str());
    }
}

bool SEASON3B::CNewUIOptionWindow::IsItemRGBAdmin() const
{
	if (Hero == NULL)
		return false;

	return ((Hero->CtlCode & CTLCODE_08OPERATOR) != 0 ||
		(Hero->CtlCode & CTLCODE_20OPERATOR) != 0);
}

bool SEASON3B::CNewUIOptionWindow::IsItemRGBEnabled() const
{
	return (m_bItemRGB && m_iItemRGBTargetType >= 0 && IsItemRGBAdmin());
}

bool SEASON3B::CNewUIOptionWindow::IsItemRGBForType(int itemType) const
{
	return (IsItemRGBEnabled() && itemType == m_iItemRGBTargetType);
}

bool SEASON3B::CNewUIOptionWindow::TrySelectItemRGBFromMouse()
{
	if (!IsItemRGBAdmin() || g_pMyInventory == NULL ||
		!g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_INVENTORY))
		return false;

	float scale = (float)m_iScaleWindows / 100.0f;
	if (scale < 0.50f) scale = 0.50f;
	if (scale > 1.50f) scale = 1.50f;

	float mouseX = MouseX;
	float mouseY = MouseY;
	if (scale != 1.0f)
	{
		mouseX = 320.0f + ((mouseX - 320.0f) / scale);
		mouseY = 240.0f + ((mouseY - 240.0f) / scale);
	}

	ITEM* pSelectedItem = NULL;
	int invenIndex = 0;
	pSelectedItem = g_pMyInventory->FindItemMousePt((int)mouseX, (int)mouseY, &invenIndex);

	if (pSelectedItem == NULL)
	{
		const int pointedIndex = g_pMyInventory->GetPointedItemIndex();
		if (pointedIndex >= 0 && pointedIndex < MAX_EQUIPMENT_INDEX)
		{
			ITEM* pEquipment = &CharacterMachine->Equipment[pointedIndex];
			if (pEquipment->Type >= 0)
				pSelectedItem = pEquipment;
		}
	}

	if (pSelectedItem == NULL || pSelectedItem->Type < 0)
		return false;

	m_iItemRGBTargetType = pSelectedItem->Type;
	m_bItemRGB = true;
	m_bItemRGBSelecting = false;
	PlayBuffer(SOUND_CLICK01);
	return true;
}

void SEASON3B::CNewUIOptionWindow::ChangeLanguage(int direction)
{
	static const char* LANG_CODE[3] = { "Por", "Eng", "Spn" };
	m_iLanguage += direction;
	if (m_iLanguage < 0) m_iLanguage = 2;
	if (m_iLanguage > 2) m_iLanguage = 0;

	g_strSelectedML = LANG_CODE[m_iLanguage];
	ReloadRuntimeLanguage();
	PlayBuffer(SOUND_CLICK01);
}

void SEASON3B::CNewUIOptionWindow::ChangeFontFamily(int direction)
{
	m_iFontFamily += direction;
	if (m_iFontFamily < 0)
		m_iFontFamily = FONT_FAMILY_COUNT - 1;
	else if (m_iFontFamily >= FONT_FAMILY_COUNT)
		m_iFontFamily = 0;

	gwinhandle->SetFontFamily(FONT_FAMILIES[m_iFontFamily]);
	PlayBuffer(SOUND_CLICK01);
}

bool SEASON3B::CNewUIOptionWindow::GetShowMonsterHP()
{
	return m_bShowMonsterHP;
}

bool SEASON3B::CNewUIOptionWindow::GetShowPlayerHP()
{
	return m_bShowPlayerHP;
}

void SEASON3B::CNewUIOptionWindow::RenderTable(float x, float y, float width, float height)
{
	EnableAlphaTest();

	glColor4f(0.0, 0.0, 0.0, 0.40000001);

	RenderColor((x + 3), (y + 2), (width - 7), (height - 7), 0.0, 0);

	EndRenderColor();

#if MAIN_UPDATE <= 603
	RenderImage(IMAGE_MAIN_TABLE_TOP_LEFT, x, y, 14.0, 14.0);

	RenderImage(IMAGE_MAIN_TABLE_TOP_RIGHT, (x + width - 14), y, 14.0, 14.0);

	RenderImage(IMAGE_MAIN_TABLE_BOTTOM_LEFT, x, (y + height - 14), 14.0, 14.0);

	RenderImage(IMAGE_MAIN_TABLE_BOTTOM_RIGHT, (x + width - 14), (y + height - 14), 14.0, 14.0);

	RenderImage(IMAGE_MAIN_TABLE_TOP_PIXEL, (x + 6), y, (width - 12), 14.0);

	RenderImage(IMAGE_MAIN_TABLE_RIGHT_PIXEL, (x + width - 14), (y + 6), 14.0, (height - 14));

	RenderImage(IMAGE_MAIN_TABLE_BOTTOM_PIXEL, (x + 6), (y + height - 14), (width - 12), 14.0);

	RenderImage(IMAGE_MAIN_TABLE_LEFT_PIXEL, x, (y + 6), 14.0, (height - 14));
#endif
}

void SEASON3B::CNewUIOptionWindow::SetAutoAttack(bool bAuto)
{
	m_bAutoAttack = bAuto;
}

bool SEASON3B::CNewUIOptionWindow::IsAutoAttack()
{
	return m_bAutoAttack;
}

void SEASON3B::CNewUIOptionWindow::SetWhisperSound(bool bSound)
{
	m_bWhisperSound = bSound;
}

bool SEASON3B::CNewUIOptionWindow::IsWhisperSound()
{
	return m_bWhisperSound;
}

void SEASON3B::CNewUIOptionWindow::SetSlideHelp(bool bHelp)
{
	m_bSlideHelp = bHelp;
}

bool SEASON3B::CNewUIOptionWindow::IsSlideHelp()
{
	return m_bSlideHelp;
}

void SEASON3B::CNewUIOptionWindow::SetVolumeLevel(int iVolume)
{
	m_iVolumeLevel = iVolume;
}

int SEASON3B::CNewUIOptionWindow::GetVolumeLevel()
{
	return m_iVolumeLevel;
}

void SEASON3B::CNewUIOptionWindow::SetRenderLevel(int iRender)
{
	m_iRenderLevel = iRender;
}

int SEASON3B::CNewUIOptionWindow::GetRenderLevel()
{
	return m_iRenderLevel;
}

void SEASON3B::CNewUIOptionWindow::SetRenderEffect(bool bHelp)
{
	m_RenderEffect = bHelp;
}

bool SEASON3B::CNewUIOptionWindow::GetRenderEffect()
{
	return m_RenderEffect;
}

void SEASON3B::CNewUIOptionWindow::SetRenderShadows(bool bHelp)
{
	m_RenderShadows = bHelp;
}

bool SEASON3B::CNewUIOptionWindow::GetRenderShadows()
{
	return m_RenderShadows;
}

void SEASON3B::CNewUIOptionWindow::SetRenderPets(bool bHelp)
{
	m_RenderPets = bHelp;
}

bool SEASON3B::CNewUIOptionWindow::GetRenderPets()
{
	return m_RenderPets;
}

void SEASON3B::CNewUIOptionWindow::SetRenderGlow(bool bHelp)
{
	m_RenderGlow = bHelp;
}

bool SEASON3B::CNewUIOptionWindow::GetRenderGlow()
{
	return m_RenderGlow;
}

void SEASON3B::CNewUIOptionWindow::SetRenderEquipment(bool bHelp)
{
	m_RenderEquipment = bHelp;
}

bool SEASON3B::CNewUIOptionWindow::GetRenderEquipment()
{
	return m_RenderEquipment;
}

void SEASON3B::CNewUIOptionWindow::SetRenderTerrain(bool bHelp)
{
	m_RenderTerrain = bHelp;
}

bool SEASON3B::CNewUIOptionWindow::GetRenderTerrain()
{
	return m_RenderTerrain;
}

void SEASON3B::CNewUIOptionWindow::SetRenderObjects(bool bHelp)
{
	m_RenderObjects = bHelp;
}

bool SEASON3B::CNewUIOptionWindow::GetRenderObjects()
{
	return m_RenderObjects;
}

void SEASON3B::CNewUIOptionWindow::SetRenderParticles(bool bEnable)
{
	m_RenderParticles = bEnable;
}

bool SEASON3B::CNewUIOptionWindow::GetRenderParticles()
{
	return m_RenderParticles;
}

int SEASON3B::CNewUIOptionWindow::GetViewDistanceLevel()
{
	return m_iLaf0ViewDistance;
}

float SEASON3B::CNewUIOptionWindow::GetViewDistanceScale()
{
	
	const float scales[3] = { 0.55f, 0.78f, 1.0f };
	return scales[m_iLaf0ViewDistance];
}

int SEASON3B::CNewUIOptionWindow::GetTextureQuality()
{
	return m_iLaf0TextureQuality;
}

void SEASON3B::CNewUIOptionWindow::change_resolution()
{
	int index = gwinhandle->GetDisplayIndex(resolutionList.as_string());

	if (index != 0xFF && gwinhandle->GetDisplayIndex() != index)
	{
		leaf::CRegKey regkey;

		regkey.SetKey(leaf::CRegKey::_HKEY_CURRENT_USER, "SOFTWARE\\Webzen\\Mu2\\Config");

		if (regkey.WriteDword("Resolution", index))
		{
			m_Resolution = index;

			double previousWidth = gwinhandle->GetScreenX();

			double previousHeight = gwinhandle->GetScreenY();

			gwinhandle->SetDisplayIndex(index, false);

			CameraFactorPtr->Init();

			OpenFont();

			ClearInput(TRUE);

			CInput& rInput = CInput::Instance();

			rInput.Create(gwinhandle->GethWnd(), WindowWidth, WindowHeight);

			g_pMoveCommandWindow->SetPos(1, 1);

			this->SetPos(m_Pos.x + static_cast<int>((GetWindowsX - previousWidth) * 0.5),
				m_Pos.y + static_cast<int>((GetWindowsY - previousHeight) * 0.5));

			g_pNewUISystem->RenderFrameUpdate(previousWidth, previousHeight);

			g_pNewUI3DRenderMng->Reload3DEffectObject(WindowWidth, WindowHeight);
		}
	}
}

void SEASON3B::CNewUIOptionWindow::change_fontsize()
{
	int fontsize = fonttextList.as_interget();

	if (fontsize != FontHeight)
	{
		gwinhandle->SetFontSize(fontsize);

		pugi::xml_document file;
		pugi::xml_parse_result res = file.load_file("Data\\Resolutions.xml");

		if (res.status == pugi::status_ok)
		{
			pugi::xml_node root = file.child("ResolutionsInfo");

			for (pugi::xml_node child = root.child("Resolution"); child; child = child.next_sibling())
			{
				std::string text_name = child.attribute("name").as_string();

				resolutionList.push_back(text_name);

				if (gwinhandle->GetDisplayIndex() == child.attribute("index").as_int())
				{
					child.attribute("font_size").set_value(fontsize);

					file.save_file("Data\\Resolutions.xml");
					return;
				}
			}
		}
	}
}

void SEASON3B::CNewUIOptionWindow::LoadResolution(const char* filename)
{
	m_ProResolutions.clear();
	pugi::xml_document file;
	pugi::xml_parse_result res = file.load_file(filename);

	if (res.status != pugi::status_ok)
	{
		return;
	}

	int fontSize = 13;
	int fontindex = 0;

	pugi::xml_node root = file.child("ResolutionsInfo");

	for (pugi::xml_node child_io = root.child("Resolution"); child_io; child_io = child_io.next_sibling())
	{
		std::string text_name = child_io.attribute("name").as_string();

		resolutionList.push_back(text_name);
		m_ProResolutions.push_back(text_name);

		if (gwinhandle->GetDisplayIndex() == child_io.attribute("index").as_int())
		{
			fontSize = child_io.attribute("font_size").as_int();
		}
	}

	root = file.child("FontSize");

	int i = 0;

	for (pugi::xml_node child_io = root.child("size"); child_io; child_io = child_io.next_sibling(), i++)
	{
		std::string text_name = child_io.attribute("fontsize").as_string();

		fonttextList.push_back(text_name);

		if (fontSize == child_io.attribute("fontsize").as_int())
		{
			fontindex = i;
		}
	}

	fonttextList.SetCurrent(fontindex);

	resolutionList.SetCurrent(gwinhandle->GetDisplayIndex());
}
