#include "stdafx.h"
#include "NewUISystem.h"
#include "NewUIRankingTop.h"
#include "NewUIWindowDrag.h"
#include "ZzzTexture.h"
#include "wsclientinline.h"
#include "CharacterManager.h"
#include "MultiLanguage.h"

namespace
{
	constexpr int PanelWidth = 400;
	constexpr int PanelHeight = 255;
	constexpr int TableX = 12;
	constexpr int TableWidth = 222;
	constexpr int HeaderY = 49;
	constexpr int RowsY = 67;
	constexpr int RowHeight = 16;
	constexpr int PreviewX = 247;
	constexpr int PreviewWidth = 141;
	constexpr int PortraitWidth = PreviewWidth - 4;
	constexpr int PortraitHeight = 139;
	constexpr float PortraitZoomStep = 0.075f;
	constexpr DWORD RequestTimeout = 4000;
	constexpr DWORD RefreshInterval = 15000;
	constexpr DWORD AppearanceTimeout = 1800;

	const char* RankingText(const char* english, const char* portuguese, const char* spanish)
	{
		const BYTE language = g_pMultiLanguage ? g_pMultiLanguage->GetLanguage() : 0;
		return language == 1 ? portuguese : language == 2 ? spanish : english;
	}

	void RankFill(float x, float y, float w, float h, BYTE r, BYTE g, BYTE b)
	{
		EnableAlphaTest(false);
		glColor4ub(r, g, b, 255);
		RenderColor(x, y, w, h, 0.f, 0);
		EndRenderColor();
	}

	struct PMSG_RANKING_PHOTO_RECV
	{
		PSWMSG_HEADER Header;
		BYTE result;
		BYTE PlayerClass;
		DWORD Equipment[12];
		char Name[11];
	};

	void SendRankingPhotoRequest(const char* name)
	{
		char safeName[11] = { 0 };
		strncpy_s(safeName, name, 10);

		CStreamPacketEngine spe;
		spe.Init(0xC1, 0xF3);
		spe << (BYTE)0xE9;
		spe.AddData(safeName, sizeof(safeName));
		spe.Send();
	}
}

SEASON3B::CNewUIRankingTop::CNewUIRankingTop()
{
	m_pNewUIMng = NULL;
	m_Pos.x = 0;
	m_Pos.y = 0;

	is_request = false;
	m_RankListView = 10;
	m_RankMaxTop = 0;
	m_RankIndexCur = 0;
	m_RankSelectIndex = -1;
	memset(this->m_RankColum, 0, sizeof(this->m_RankColum));
	memset(this->m_RankName, 0, sizeof(this->m_RankName));
}

SEASON3B::CNewUIRankingTop::~CNewUIRankingTop()
{
	Release();
}

bool SEASON3B::CNewUIRankingTop::Create(CNewUIManager* pNewUIMng, float x, float y)
{
	bool Success = false;

	if (pNewUIMng)
	{
		m_pNewUIMng = pNewUIMng;

		m_pNewUIMng->AddUIObj(INTERFACE_RANKING_TOP, this);

		this->LoadImages();

		this->SetPos(x, y);

		this->SetInfo();

		this->Show(false);

		Success = true;
	}
	return Success;
}

void SEASON3B::CNewUIRankingTop::Release()
{
	if (m_pNewUIMng)
	{
		m_pNewUIMng->RemoveUIObj(this);

		this->UnloadImages();

		m_RankList.clear();
	}
}

void SEASON3B::CNewUIRankingTop::SetInfo()
{
	m_RenderCharacter.Init(0);
	m_RenderCharacter.SetArrangeType(0, 0, 0);
	m_RenderCharacter.SetSize(PortraitWidth, PortraitHeight);
	m_RenderCharacter.CopyPlayer();
	m_RenderCharacter.SetAutoupdatePlayer(TRUE);
	m_RenderCharacter.SetAnimation(AT_STAND1);
	m_RenderCharacter.SetAngle(90.f);
	m_RenderCharacter.SetZoom(1.f);


	m_pScrollBar.Create(m_Pos.x + 235, m_Pos.y + RowsY, 160);
	m_pScrollBar.SetPercent(0.0);
}

void SEASON3B::CNewUIRankingTop::SetPos(float x, float y)
{
	m_Pos.x = x;
	m_Pos.y = y;
	m_RenderCharacter.SetPosition(x + PreviewX + 2, y + HeaderY + 2);
	m_pScrollBar.SetPos(m_Pos.x + 235, m_Pos.y + RowsY);
}

void SEASON3B::CNewUIRankingTop::LoadImages()
{
	LoadBitmap("Interface\\HUD\\top_back_1.tga", IMAGE_TOP_BACK1, GL_LINEAR);


	LoadBitmap("Interface\\HUD\\VipLevel1.tga", IMAGE_TOP_LEVEL1, GL_LINEAR, GL_CLAMP_TO_EDGE, true, false);
	LoadBitmap("Interface\\HUD\\VipLevel2.tga", IMAGE_TOP_LEVEL2, GL_LINEAR, GL_CLAMP_TO_EDGE, true, false);
	LoadBitmap("Interface\\HUD\\VipLevel3.tga", IMAGE_TOP_LEVEL3, GL_LINEAR, GL_CLAMP_TO_EDGE, true, false);
}

void SEASON3B::CNewUIRankingTop::UnloadImages()
{
	DeleteBitmap(IMAGE_TOP_BACK1);


	DeleteBitmap(IMAGE_TOP_LEVEL1);
	DeleteBitmap(IMAGE_TOP_LEVEL2);
	DeleteBitmap(IMAGE_TOP_LEVEL3);
}

bool SEASON3B::CNewUIRankingTop::UpdateKeyEvent()
{
	if (IsVisible() == true)
	{
		if (SEASON3B::IsPress(VK_ESCAPE))
		{
			g_pNewUISystem->Hide(INTERFACE_RANKING_TOP);
			return false;
		}

		if (SEASON3B::IsRelease(VK_LEFT))
		{
			this->RequestServerRankingInfo((BYTE)(m_RankIndexCur - 1));
			return false;
		}
		if (SEASON3B::IsRelease(VK_RIGHT))
		{
			this->RequestServerRankingInfo((BYTE)(m_RankIndexCur + 1));
			return false;
		}
	}

	return true;
}

bool SEASON3B::CNewUIRankingTop::UpdateMouseEvent()
{
	if (ProcessWindowDrag(this, (int)m_Pos.x, (int)m_Pos.y, PanelWidth, PanelHeight, 27, 28))
		return false;

	if (SEASON3B::CheckMouseIn(m_Pos.x, m_Pos.y, PanelWidth, PanelHeight))
	{
		if (SEASON3B::CheckMouseIn(m_Pos.x + PanelWidth - 25.f, m_Pos.y + 3.5f, 19.f, 19.f) && SEASON3B::IsRelease(VK_LBUTTON))
		{
			g_pNewUISystem->Hide(INTERFACE_RANKING_TOP);
			return false;
		}

		if (SEASON3B::IsRelease(VK_LBUTTON))
		{
			if (m_RankMaxTop > 0 && m_RankIndexCur > 0 && SEASON3B::CheckMouseIn(m_Pos.x + TableX, m_Pos.y + 229, 28, 18))
			{
				RequestServerRankingInfo(static_cast<BYTE>(m_RankIndexCur - 1));
				return false;
			}
			if (m_RankIndexCur + 1 < m_RankMaxTop && SEASON3B::CheckMouseIn(m_Pos.x + 206, m_Pos.y + 229, 28, 18))
			{
				RequestServerRankingInfo(static_cast<BYTE>(m_RankIndexCur + 1));
				return false;
			}
			if (SEASON3B::CheckMouseIn(m_Pos.x + 306, m_Pos.y + 229, 82, 18))
			{
				if (m_RankMaxTop == 0) RequestRankingCategories();
				else
				{
					m_PhotoUnavailable = false;
					RequestServerRankingInfo(static_cast<BYTE>(m_RankIndexCur));
				}
				return false;
			}
		}

		size_t secure = 0;
		size_t current = 0;
		size_t good_count = m_RankList.size();

		if (good_count > m_RankListView)
		{
			double prev = m_pScrollBar.GetPercent();

			if (SEASON3B::CheckMouseIn(m_Pos.x + TableX, m_Pos.y + RowsY, TableWidth, RowHeight * m_RankListView))
			{
				if (MouseWheel <= 0)
				{
					if (MouseWheel < 0)
					{
						MouseWheel = 0;
						prev += 0.1;
						if (prev > 1.0)
							prev = 1.0;
						m_pScrollBar.SetPercent(prev);
					}
				}
				else
				{
					MouseWheel = 0;
					prev -= 0.1;
					if (prev < 0.0)
						prev = 0.0;
					m_pScrollBar.SetPercent(prev);
				}
			}
			m_pScrollBar.UpdateMouseEvent();

			current = static_cast<size_t>((good_count - m_RankListView) * m_pScrollBar.GetPercent());
		}

		for (size_t i = current; i < good_count && secure < m_RankListView; i++, secure++)
		{
			if (SEASON3B::CheckMouseIn(m_Pos.x + TableX, m_Pos.y + RowsY + secure * RowHeight, TableWidth, RowHeight) && SEASON3B::IsRelease(VK_LBUTTON))
			{
				if (m_RankSelectIndex == i && !m_PhotoUnavailable) return false;
				m_RankSelectIndex = i;
				m_PhotoReady = false;
				m_PhotoUnavailable = false;
				m_PhotoRequest.clear();
				// Nao deixa a montaria do personagem anterior aparecer enquanto
				// a foto do novo personagem ainda esta chegando do servidor.
				m_RenderCharacter.ClearMountPreview();
				RequestSelectedPhoto();
			}
		}

		if (SEASON3B::CheckMouseIn(m_Pos.x + PreviewX + 2, m_Pos.y + HeaderY + 2, PortraitWidth, PortraitHeight))
		{
			if (MouseRButtonPush)
				m_RenderCharacter.SetZoom(1.f);
			if (MouseWheel != 0)
			{
				const float zoom = m_RenderCharacter.GetCurrentZoom() + MouseWheel * PortraitZoomStep;
				m_RenderCharacter.SetZoom(max(0.68f, min(zoom, 1.17f)));
				MouseWheel = 0;
			}
		}
		m_RenderCharacter.DoMouseAction();
		// The ranking viewer starts from a copy of the local player. Do not
		// inherit the local administrator/Webzen marker into ranked players.
		CHARACTER* Photo = m_RenderCharacter.GetPhotoChar();
		Photo->CtlCode = 0;
		Photo->EtcPart = 0;
	}

	return !SEASON3B::CheckMouseIn(m_Pos.x, m_Pos.y, PanelWidth, PanelHeight);
}

bool SEASON3B::CNewUIRankingTop::Render()
{
	EnableAlphaTest(true);

	glColor4f(1.f, 1.f, 1.f, 1.f);

	this->RenderFrame();

	this->RenderTexte();

	DisableAlphaBlend();

	if (m_PhotoReady) m_RenderCharacter.RenderRankingPortrait();

	return true;
}

bool SEASON3B::CNewUIRankingTop::Update()
{
	if (IsVisible())
	{
		m_pScrollBar.Update();
		const DWORD now = GetTickCount();
		if (is_request && now - m_RankingRequestedAt >= RequestTimeout)
			is_request = false;
		if (!m_PhotoRequest.empty() && now - m_PhotoRequestedAt >= AppearanceTimeout)
		{
			const bool selected = m_RankSelectIndex < m_RankList.size() &&
				m_PhotoRequest == m_RankList[m_RankSelectIndex].Name;
			m_PhotoRequest.clear();
			if (selected) m_PhotoUnavailable = true;
			else RequestSelectedPhoto();
		}
		if (m_HasRanking && !is_request && now - m_RankingRequestedAt >= RefreshInterval)
			RequestServerRankingInfo(static_cast<BYTE>(m_RankIndexCur));
	}
	return true;
}

float SEASON3B::CNewUIRankingTop::GetLayerDepth()
{
	return 10.0f;
}

void SEASON3B::CNewUIRankingTop::EventOrderWindows(double previousWidth, double previousHeight)
{
	const float x = m_Pos.x + static_cast<float>((GetWindowsX - previousWidth) * 0.5);
	const float y = m_Pos.y + static_cast<float>((GetWindowsY - previousHeight) * 0.5);
	const float maxX = (std::max)(0.f, static_cast<float>(GetWindowsX) - PanelWidth);
	const float maxY = (std::max)(0.f, static_cast<float>(GetWindowsY) - PanelHeight);
	SetPos((std::max)(0.f, (std::min)(x, maxX)), (std::max)(0.f, (std::min)(y, maxY)));
}

void SEASON3B::CNewUIRankingTop::OpenningProcess()
{
	is_request = false;
	m_RankMaxTop = 0;
	m_RankIndexCur = 1;
	m_RankName[0] = m_RankColum[0] = 0;
	m_PhotoReady = false;
	m_PhotoUnavailable = false;
	m_PhotoRequest.clear();
	m_HasRanking = false;
	m_RankList.clear();
	m_RankSelectIndex = -1;

	RequestRankingCategories();

	m_pScrollBar.SetPercent(0.0);

	m_RenderCharacter.CopyPlayer();
	m_RenderCharacter.SetZoom(1.f);
	m_RenderCharacter.SetAutoupdatePlayer(FALSE);
	m_RenderCharacter.ClearMountPreview();
	m_RenderCharacter.GetPhotoChar()->CtlCode = 0;
	m_RenderCharacter.GetPhotoChar()->EtcPart = 0;
}

void SEASON3B::CNewUIRankingTop::ClosingProcess()
{
}

void SEASON3B::CNewUIRankingTop::RenderFrame()
{
	const float x = m_Pos.x, y = m_Pos.y;
	RankFill(x, y, PanelWidth, PanelHeight, 91, 94, 103);
	RankFill(x + 1, y + 1, PanelWidth - 2, PanelHeight - 2, 17, 21, 28);
	RankFill(x + 1, y + 1, PanelWidth - 2, 30, 34, 39, 48);
	RankFill(x + PreviewX - 1, y + HeaderY - 1, PreviewWidth + 2, 178, 82, 86, 95);
	glColor4f(1.f, 1.f, 1.f, 1.f);
	RenderImageF(IMAGE_TOP_BACK1, x + PreviewX, y + HeaderY, PreviewWidth, 143, 74.f, 168.f, 505.f, 570.f);
	RankFill(x + PreviewX, y + 192, PreviewWidth, 34, 15, 21, 30);
}

void SEASON3B::CNewUIRankingTop::RenderTexte()
{
	const int x = m_Pos.x;
	const int y = m_Pos.y;
	auto* text = g_pRenderText;
	text->SetBgColor(0);
	text->SetFont(g_hFontBold);
	text->SetTextColor(CLRDW_GOLD);
	text->RenderFont(x + TableX, y + 7, TextGlobal[27], 180, 17, RT3_SORT_LEFT);
	text->RenderFont(x + PanelWidth - 25, y + 6, "X", 19, 17, RT3_SORT_CENTER);

	text->SetFont(g_hFont);
	text->SetTextColor(CLRDW_WHITE);
	if (m_RankName[0])
		text->RenderFont(x + TableX, y + 32, m_RankName, TableWidth, 16, RT3_SORT_LEFT);
	text->RenderFont(x + PreviewX, y + 32, RankingText("Appearance", "Aparencia", "Apariencia"), PreviewWidth, 16, RT3_SORT_CENTER);

	RankFill(x + TableX, y + HeaderY, TableWidth, 18, 52, 57, 67);
	text->RenderFont(x + TableX, y + HeaderY, "#", 24, 18, RT3_SORT_CENTER);
	text->RenderFont(x + 46, y + HeaderY, GlobalText[1389], 67, 18, RT3_SORT_LEFT);
	text->RenderFont(x + 113, y + HeaderY, GlobalText[1973], 76, 18, RT3_SORT_LEFT);
	if (m_RankColum[0])
		text->RenderFont(x + 190, y + HeaderY, m_RankColum, 44, 18, RT3_SORT_CENTER);

	const size_t count = m_RankList.size();
	const size_t first = count > m_RankListView
		? static_cast<size_t>((count - m_RankListView) * m_pScrollBar.GetPercent()) : 0;
	for (size_t row = 0; row < m_RankListView && first + row < count; ++row)
	{
		const size_t i = first + row;
		auto& entry = m_RankList[i];
		const int rowY = y + RowsY + static_cast<int>(row) * RowHeight;
		if (i == m_RankSelectIndex)
		{
			RankFill(x + TableX, rowY, TableWidth, RowHeight - 1, 54, 65, 81);
			RankFill(x + TableX, rowY, 2, RowHeight - 1, 206, 178, 105);
		}
		else if (SEASON3B::CheckMouseIn(x + TableX, rowY, TableWidth, RowHeight))
			RankFill(x + TableX, rowY, TableWidth, RowHeight - 1, 41, 48, 59);
		else if (row % 2 == 0)
			RankFill(x + TableX, rowY, TableWidth, RowHeight - 1, 26, 32, 42);

		char value[32];
		sprintf_s(value, "%02u", static_cast<unsigned>(i + 1));
		text->RenderFont(x + TableX, rowY, value, 24, RowHeight, RT3_SORT_CENTER);
		text->RenderFont(x + 46, rowY, entry.GetName(), 67, RowHeight, RT3_SORT_LEFT);
		const BYTE vip = entry.GetVip();
		if (vip >= 1 && vip <= 3)
			SEASON3B::RenderImage(IMAGE_TOP_BACK3 + vip, x + 35, rowY + 3, 9.f, 9.f, 0.f, 0.f, 1.f, 1.f, -1);
		text->RenderFont(x + 113, rowY, entry.GetClass(), 76, RowHeight, RT3_SORT_LEFT);
		sprintf_s(value, "%lu", static_cast<unsigned long>(entry.GetScore()));
		text->RenderFont(x + 190, rowY, value, 44, RowHeight, RT3_SORT_CENTER);
	}

	if (count == 0)
	{
		const char* status = is_request ? RankingText("Loading...", "Carregando...", "Cargando...") :
			m_HasRanking ? RankingText("No scores yet", "Sem pontuacao", "Sin puntuacion") :
			RankingText("Ranking unavailable", "Ranking indisponivel", "Ranking no disponible");
		text->RenderFont(x + TableX, y + 116, status, TableWidth, 20, RT3_SORT_CENTER);
	}
	if (m_RankSelectIndex < count)
	{
		auto& entry = m_RankList[m_RankSelectIndex];
		if (!m_PhotoReady)
		{
			const char* status = m_PhotoRequest.empty() ?
				RankingText("Select again to retry", "Selecione de novo", "Selecciona de nuevo") :
				RankingText("Loading appearance...", "Carregando aparencia...", "Cargando apariencia...");
			text->RenderFont(x + PreviewX, y + 119, status, PreviewWidth, 20, RT3_SORT_CENTER);
		}

		char name[32];
		sprintf_s(name, "#%u  %s", static_cast<unsigned>(m_RankSelectIndex + 1), entry.GetName());
		text->SetTextColor(CLRDW_GOLD);
		text->RenderFont(x + PreviewX, y + 193, name, PreviewWidth, 16, RT3_SORT_CENTER);
		text->SetTextColor(CLRDW_WHITE);
		text->RenderFont(x + PreviewX, y + 209, entry.GetClass(), PreviewWidth, 15, RT3_SORT_CENTER);
	}

	const auto drawButton = [&](int left, int width, const char* label, bool enabled)
	{
		RankFill(x + left, y + 229, width, 18, 45, 52, 62);
		text->SetTextColor(enabled ? CLRDW_WHITE : RGBA(133, 138, 146, 255));
		text->RenderFont(x + left, y + 229, label, width, 18, RT3_SORT_CENTER);
	};
	drawButton(TableX, 28, "<", m_RankMaxTop > 0 && m_RankIndexCur > 0);
	drawButton(206, 28, ">", m_RankIndexCur + 1 < m_RankMaxTop);
	drawButton(306, 82, RankingText("Refresh", "Atualizar", "Actualizar"), !is_request);
	if (m_RankMaxTop > 0)
	{
		char page[24];
		sprintf_s(page, "%u / %u", static_cast<unsigned>(m_RankIndexCur + 1), static_cast<unsigned>(m_RankMaxTop));
		text->SetTextColor(CLRDW_WHITE);
		text->RenderFont(x + 40, y + 229, page, 166, 18, RT3_SORT_CENTER);
	}
	if (count > m_RankListView) m_pScrollBar.Render();
}
void SEASON3B::CNewUIRankingTop::ReceiveRankingInfo(BYTE* ReceiveBuffer)
{
	if (!ReceiveBuffer) return;
	if (ReceiveBuffer[0] == 0xC1)
	{
		// F3:E7 uses a short header followed by a 32-bit category count.
		constexpr int headerSize = 4;
		if (ReceiveBuffer[1] != headerSize + sizeof(int) ||
			ReceiveBuffer[2] != 0xF3 || ReceiveBuffer[3] != 0xE7)
			return;
		int count = 0;
		memcpy(&count, ReceiveBuffer + headerSize, sizeof(count));
		is_request = false;
		m_RankMaxTop = count > 0 && count <= 255 ? count : 0;
		if (m_RankMaxTop > 0)
		{
			if (m_RankIndexCur >= m_RankMaxTop) m_RankIndexCur = 0;
			RequestServerRankingInfo(static_cast<BYTE>(m_RankIndexCur));
		}
		return;
	}
	if (ReceiveBuffer[0] != 0xC2) return;
	if (ReceiveBuffer[4] == 0xE9)
	{
		const int size = (static_cast<int>(ReceiveBuffer[1]) << 8) | ReceiveBuffer[2];
		if (size != sizeof(PMSG_RANKING_PHOTO_RECV) || m_PhotoRequest.empty())
			return;
		auto* PhotoData = reinterpret_cast<PMSG_RANKING_PHOTO_RECV*>(ReceiveBuffer);
		char name[12] = {};
		memcpy(name, PhotoData->Name, sizeof(PhotoData->Name));
		if (m_PhotoRequest != name) return;
		const bool samePlayer = m_RankSelectIndex < m_RankList.size() &&
			m_PhotoRequest == m_RankList[m_RankSelectIndex].GetName();
		m_PhotoRequest.clear();
		if (IsVisible() && !samePlayer)
			RequestSelectedPhoto();
		if (IsVisible() && samePlayer) m_PhotoUnavailable = PhotoData->result != 1;
		if (IsVisible() && samePlayer && PhotoData->result == 1)
		{
			BYTE Class = gCharacterManager.ChangeServerClassTypeToClientClassType(PhotoData->PlayerClass);
			CHARACTER* Photo = m_RenderCharacter.GetPhotoChar();
			if (m_PhotoReady && Photo->Class == Class &&
				memcmp(m_PhotoEquipment, PhotoData->Equipment, sizeof(m_PhotoEquipment)) == 0)
				return;
			if (Photo->Class != Class)
			{
				Photo->Class = Class;
				SetChangeClass(Photo);
			}
			// Limpa completamente o estado anterior antes de aplicar o pacote.
			// Se o jogador selecionado realmente tiver montaria, o proprio pacote
			// volta a cria-la; caso contrario ela nao fica herdada da foto anterior.
			m_RenderCharacter.ClearMountPreview();
			// The ranking packet ends at the wing core. The shared appearance
			// decoder also expects a thirteenth slot for the national flag.
			DWORD equipment[13];
			memcpy(equipment, PhotoData->Equipment, sizeof(PhotoData->Equipment));
			equipment[12] = 0xFFF80000u | 12u;
			m_RenderCharacter.SetEquipmentPacket(equipment);
			memcpy(m_PhotoEquipment, PhotoData->Equipment, sizeof(m_PhotoEquipment));
			m_RenderCharacter.ResetPortraitFraming();
			m_PhotoReady = true;
			Photo->CtlCode = 0;
			Photo->EtcPart = 0;
			// Recalcula a pose depois de trocar o helper. Sem isso, a janela
			// mantinha a animacao montada copiada do jogador local.
			m_RenderCharacter.SetAnimation(AT_STAND1);
		}
		return;
	}

}

void SEASON3B::CNewUIRankingTop::ReceiveRankingListInfo(BYTE* ReceiveBuffer)
{
	if (ReceiveBuffer == NULL || ReceiveBuffer[0] != 0xC2)
	{
		is_request = false;
		return;
	}

	const int packetSize = (((int)ReceiveBuffer[1]) << 8) | ReceiveBuffer[2];
	if (packetSize < (int)sizeof(PHEADER_RANKING_LIST))
	{
		is_request = false;
		return;
	}

	LPPHEADER_RANKING_LIST Data = (LPPHEADER_RANKING_LIST)ReceiveBuffer;

	const bool sameRanking = m_HasRanking && m_RankIndexCur == Data->index;
	const std::string selected = sameRanking && m_RankSelectIndex < m_RankList.size()
		? m_RankList[m_RankSelectIndex].Name : std::string();
	m_RankList.clear();
	if (!sameRanking) m_pScrollBar.SetPercent(0.0);
	m_HasRanking = true;

	this->m_RankIndexCur = Data->index;

	m_RankSelectIndex = -1;

	memset(this->m_RankName, 0, sizeof(this->m_RankName));

	memset(this->m_RankColum, 0, sizeof(this->m_RankColum));
	strncpy_s(this->m_RankName, sizeof(this->m_RankName), Data->rankname, sizeof(Data->rankname) - 1);
	strncpy_s(this->m_RankColum, sizeof(this->m_RankColum), Data->col2, sizeof(Data->col2) - 1);

	int offset = sizeof(PHEADER_RANKING_LIST);
	const int maxPacketEntries = (packetSize - offset) / sizeof(PCREATE_RANKING_INFO);
	const int safeCount = (Data->count < 0) ? 0 : ((Data->count > maxPacketEntries) ? maxPacketEntries : Data->count);

	for (int n = 0; n < safeCount; n++)
	{
		LPPCREATE_RANKING_INFO Data2 = (LPPCREATE_RANKING_INFO)(ReceiveBuffer + offset);
		char safeName[sizeof(Data2->Name) + 1] = { 0 };
		memcpy(safeName, Data2->Name, sizeof(Data2->Name));

		BYTE Class = gCharacterManager.ChangeServerClassTypeToClientClassType(Data2->PlayerClass);

		m_RankList.push_back(TEMPLATE_RANKING(safeName, gCharacterManager.GetCharacterClassText(Class), Data2->LevelVip, Data2->TotalScore));

		offset += (sizeof(PCREATE_RANKING_INFO));
	}

	std::stable_sort(m_RankList.begin(), m_RankList.end(), [](const TEMPLATE_RANKING& a, const TEMPLATE_RANKING& b) {
		return a.Score > b.Score; // Orden descendente
		});
	is_request = false;
	if (!m_RankList.empty())
	{
		const auto found = std::find_if(m_RankList.begin(), m_RankList.end(),
			[&](const TEMPLATE_RANKING& row) { return row.Name == selected; });
		m_RankSelectIndex = found == m_RankList.end() ? 0 : found - m_RankList.begin();
		if (found == m_RankList.end())
		{
			m_PhotoReady = false;
			m_PhotoUnavailable = false;
			m_PhotoRequest.clear();
		}
		if (!m_PhotoUnavailable) RequestSelectedPhoto();
	}
	else
	{
		m_PhotoReady = false;
		m_PhotoRequest.clear();
	}
}

void SEASON3B::CNewUIRankingTop::RequestRankingCategories()
{
	if (is_request) return;
	is_request = true;
	m_RankingRequestedAt = GetTickCount();
	SendRequestMaxRanking();
}

void SEASON3B::CNewUIRankingTop::RequestServerRankingInfo(BYTE Index)
{
	if (is_request == false && (Index >= 0 && Index < m_RankMaxTop))
	{
		is_request = true;
		m_RankingRequestedAt = GetTickCount();
		SendRequestRankingInfo(Index);
	}
}

void SEASON3B::CNewUIRankingTop::RequestSelectedPhoto()
{
	if (!m_PhotoRequest.empty() || m_RankSelectIndex >= m_RankList.size())
		return;
	m_PhotoUnavailable = false;
	m_PhotoRequestedAt = GetTickCount();
	m_PhotoRequest = m_RankList[m_RankSelectIndex].GetName();
	SendRankingPhotoRequest(m_PhotoRequest.c_str());
}