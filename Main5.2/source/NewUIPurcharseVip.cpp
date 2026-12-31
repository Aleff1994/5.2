#include "stdafx.h"
#include "CGMProtect.h"
#include "NewUISystem.h"
#include "wsclientinline.h"
#include "NewUIPurcharseVip.h"
#include "MultiLanguage.h"

namespace
{
	const float Width = 394.f;
	const float Height = 322.f;
	const float ColumnStart = 13.f, ColumnWidth = 189.f;

	const char* VipText(const char* english, const char* portuguese, const char* spanish)
	{
		const BYTE language = g_pMultiLanguage ? g_pMultiLanguage->GetLanguage() : 0;
		return language == 1 ? portuguese : language == 2 ? spanish : english;
	}

	void Fill(float x, float y, float w, float h, BYTE r, BYTE g, BYTE b)
	{
		EnableAlphaTest(false);
		glColor4ub(r, g, b, 255);
		RenderColor(x, y, w, h, 0.f, 0);
		EndRenderColor();
	}

	struct VipMetal
	{
		BYTE r, g, b;
		BYTE shadowR, shadowG, shadowB;
	};

	const VipMetal Bronze = {182, 115, 68, 56, 31, 22};
	const VipMetal Silver = {144, 170, 193, 27, 39, 53};
	const VipMetal Gold = {194, 152, 74, 52, 42, 22};

	void MetalFrame(float x, float y, float w, float h, const VipMetal& metal)
	{
		Fill(x, y, w, h, metal.shadowR, metal.shadowG, metal.shadowB);
		Fill(x + 2, y + 2, w - 4, h - 4, 16, 17, 20);
		Fill(x + 2, y + 2, w - 4, 1, metal.r, metal.g, metal.b);
		Fill(x + 2, y + h - 3, w - 4, 1, metal.r, metal.g, metal.b);
		for (const float corner : {x, x + w - 10.f})
		{
			Fill(corner, y, 10, 2, metal.r, metal.g, metal.b);
			Fill(corner, y + h - 2, 10, 2, metal.r, metal.g, metal.b);
			const float edge = corner == x ? corner : corner + 8.f;
			Fill(edge, y, 2, 10, metal.r, metal.g, metal.b);
			Fill(edge, y + h - 10, 2, 10, metal.r, metal.g, metal.b);
		}
	}

	void KeyMedallion(float centerX, float centerY, const VipMetal& metal)
	{
		constexpr int sides = 32;
		const float cx = ConvertX(centerX);
		const float cy = WindowHeight - ConvertY(centerY);
		const float outerX = ConvertX(37.f), outerY = ConvertY(37.f);
		EnableAlphaTest(false);
		DisableTexture();
		glBegin(GL_TRIANGLE_FAN);
		glColor4ub(metal.shadowR, metal.shadowG, metal.shadowB, 255);
		glVertex2f(cx, cy);
		glColor4ub(17, 18, 21, 255);
		for (int i = 0; i <= sides; ++i)
		{
			const float a = i * 6.2831853f / sides;
			glVertex2f(cx + cosf(a) * outerX, cy + sinf(a) * outerY);
		}
		glEnd();

		glBegin(GL_LINE_LOOP);
		glColor4ub(metal.r, metal.g, metal.b, 164);
		for (int i = 0; i < sides; ++i)
		{
			const float a = i * 6.2831853f / sides;
			glVertex2f(cx + cosf(a) * outerX, cy + sinf(a) * outerY);
		}
		glEnd();
		EndRenderColor();
		EnableAlphaTest(false);
	}

	std::string OfferPrice(const TEMPLATE_MEMBERSHIP& offer)
	{
		std::string price;
		for (int currency = 0; currency < 3; ++currency)
		{
			if (offer.Coin[currency] <= 0)
				continue;
			char value[40];
			sprintf_s(value, "%d %s", offer.Coin[currency], TextGlobal[58 + currency]);
			if (!price.empty())
				price += " + ";
			price += value;
		}
		return price;
	}

	void Line(float x, float y, const char* text, float width, const DWORD color, BOOL bold = FALSE)
	{
		g_pRenderText->SetBgColor(0);
		g_pRenderText->SetFont(bold ? g_hFontBold : g_hFont);
		g_pRenderText->SetTextColor(color);
		g_pRenderText->RenderFont(x, y, text, width, 15, width ? RT3_SORT_CENTER : RT3_SORT_LEFT);
	}
}

SEASON3B::CNewUIPurcharseVip::CNewUIPurcharseVip()
	: m_pNewUIMng(NULL), m_Pos(), targetIndex(0), m_Duration(0)
{
}

SEASON3B::CNewUIPurcharseVip::~CNewUIPurcharseVip()
{
	Release();
}

bool SEASON3B::CNewUIPurcharseVip::Create(CNewUIManager* manager, float x, float y)
{
	if (!manager)
		return false;

	m_pNewUIMng = manager;
	manager->AddUIObj(INTERFACE_SHOW_VIP, this);
	LoadImages();
	SetPos(x, y);
	SetInfo();
	Show(false);
	return true;
}

void SEASON3B::CNewUIPurcharseVip::Release()
{
	if (m_pNewUIMng)
	{
		m_pNewUIMng->RemoveUIObj(this);
		m_pNewUIMng = NULL;
		UnloadImages();
	}
	shopList.clear();
	m_Durations.clear();
	m_Plans.clear();
}

void SEASON3B::CNewUIPurcharseVip::SetPos(float x, float y)
{
	m_Pos.x = static_cast<LONG>(x - (Width - 214.f) / 2.f);
	m_Pos.y = static_cast<LONG>(y);
}

void SEASON3B::CNewUIPurcharseVip::SetInfo()
{
	shopList.assign(GMProtect->CustomBuyVip.begin(), GMProtect->CustomBuyVip.end());
	m_Durations.clear();
	m_Plans.clear();
	for (const auto& offer : shopList)
	{
		if (offer.CntDays <= 0 || offer.AccountLevel <= 0)
			continue;
		m_Durations.push_back(offer.CntDays);
		m_Plans.push_back(offer.AccountLevel);
	}
	std::sort(m_Durations.begin(), m_Durations.end());
	m_Durations.erase(std::unique(m_Durations.begin(), m_Durations.end()), m_Durations.end());
	std::sort(m_Plans.begin(), m_Plans.end());
	m_Plans.erase(std::unique(m_Plans.begin(), m_Plans.end()), m_Plans.end());
	for (int rank = 1; rank <= 3; ++rank)
	{
		char section[16];
		sprintf_s(section, "VIP%d", rank);
		const char* config = ".\\Data\\Custom\\VipComparison.ini";
		m_PlanRates[rank].zen = static_cast<int>(GetPrivateProfileIntA(section, "ZenFactor", -1, config));
		m_PlanRates[rank].reset = static_cast<int>(GetPrivateProfileIntA(section, "ResetPoints", -1, config));
		m_PlanRates[rank].chaos10 = static_cast<int>(GetPrivateProfileIntA(section, "ChaosPlus10", -1, config));
	}
	OpenningProcess();
}

void SEASON3B::CNewUIPurcharseVip::LoadImages()
{
	LoadBitmap("Interface\\HUD\\membership_data.tga", IMAGE_MEMBERSHIP_DATA, GL_LINEAR);
}

void SEASON3B::CNewUIPurcharseVip::UnloadImages()
{
	DeleteBitmap(IMAGE_MEMBERSHIP_DATA);
}

bool SEASON3B::CNewUIPurcharseVip::UpdateKeyEvent()
{
	if (IsVisible() && SEASON3B::IsPress(VK_ESCAPE))
	{
		if (CanPurchase(targetIndex))
			targetIndex = shopList.size();
		else
			g_pNewUISystem->Hide(INTERFACE_SHOW_VIP);
		return false;
	}
	return true;
}

size_t SEASON3B::CNewUIPurcharseVip::FindOffer(size_t column) const
{
	if (m_Durations.empty() || column >= m_Plans.size())
		return shopList.size();

	for (size_t i = 0; i < shopList.size(); ++i)
		if (shopList[i].AccountLevel == m_Plans[column] && shopList[i].CntDays == m_Durations[m_Duration])
			return i;
	return shopList.size();
}

bool SEASON3B::CNewUIPurcharseVip::UpdateMouseEvent()
{
	const float x = m_Pos.x, y = m_Pos.y;
	if (!SEASON3B::CheckMouseIn(x, y, Width, Height))
		return true;
	if (!SEASON3B::IsRelease(VK_LBUTTON))
		return false;

	if (SEASON3B::CheckMouseIn(x + Width - 25.f, y + 4.f, 19.f, 19.f))
	{
		g_pNewUISystem->Hide(INTERFACE_SHOW_VIP);
		return false;
	}

	if (CanPurchase(targetIndex))
	{
		if (SEASON3B::CheckMouseIn(x + 20.f, y + 286.f, 99.f, 19.f))
			targetIndex = shopList.size();
		else if (SEASON3B::CheckMouseIn(x + Width - 148.f, y + 286.f, 128.f, 19.f))
		{
			const int offer = shopList[targetIndex].Index;
			targetIndex = shopList.size();
			SendRequestPurcharseMembership(offer);
			PlayBuffer(SOUND_CLICK01);
			g_pNewUISystem->Hide(INTERFACE_SHOW_VIP);
		}
		return false;
	}

	if (!m_Durations.empty() && SEASON3B::CheckMouseIn(x + 76.f, y + 43.f, 180.f, 19.f))
	{
		if (m_Durations.size() <= 3)
		{
			const float width = 180.f / m_Durations.size();
			const size_t selected = static_cast<size_t>((MouseX - x - 76.f) / width);
			if (selected < m_Durations.size())
				m_Duration = selected;
		}
		else
			m_Duration = (m_Duration + 1) % m_Durations.size();
		return false;
	}

	if (m_Plans.size() > 2 && SEASON3B::CheckMouseIn(x + Width - 104, y + 43, 90, 19))
	{
		m_PlanPage = (m_PlanPage + 1) % ((m_Plans.size() + 1) / 2);
		return false;
	}
	for (size_t column = 0; column < 2; ++column)
	{
		const size_t offer = FindOffer(m_PlanPage * 2 + column);
		if (offer >= shopList.size() || !CanPurchase(offer))
			continue;
		if (SEASON3B::CheckMouseIn(x + ColumnStart + 4 + column * ColumnWidth, y + 277.f, ColumnWidth - 17.f, 23.f))
		{
			targetIndex = offer;
			break;
		}
	}
	return false;
}

bool SEASON3B::CNewUIPurcharseVip::CanPurchase(size_t index) const
{
	if (index >= shopList.size())
		return false;
	const auto& offer = shopList[index];
	return CharacterMachine->AccountLevel < offer.AccountLevel && (offer.Coin[0] || offer.Coin[1] || offer.Coin[2]);
}

bool SEASON3B::CNewUIPurcharseVip::Render()
{
	EnableAlphaTest(false);
	const float x = m_Pos.x, y = m_Pos.y;
	MetalFrame(x, y, Width, Height, Gold);
	Fill(x + 7, y + 7, Width - 14, 31, 31, 25, 20);
	Fill(x + 7, y + 38, Width - 14, 1, 125, 97, 56);
	Line(x, y + 9, VipText("VIP Store", "Loja VIP", "Tienda VIP"), Width, CLRDW_GOLD, TRUE);
	Fill(x + Width - 25, y + 4, 19, 19, 75, 44, 26);
	Line(x + Width - 25, y + 4, "X", 19, CLRDW_WHITE, TRUE);

	char text[160];
	const int account = CharacterMachine->AccountLevel;
	if (account > 0)
		sprintf_s(text, "VIP %d  |  %s %.19s", account, VipText("Expires", "Vence", "Vence"), CharacterMachine->AccountExpireDate);
	else
		strcpy_s(text, VipText("Account: Free", "Conta: Free", "Cuenta: Free"));
	Line(x, y + 23, text, Width, CLRDW_WHITE);

	Line(x + 16, y + 45, VipText("Duration", "Duracao", "Duracion"), 0, CLRDW_WHITE);
	if (!m_Durations.empty())
	{
		const size_t count = m_Durations.size() <= 3 ? m_Durations.size() : 1;
		const float width = 180.f / count;
		for (size_t i = 0; i < count; ++i)
		{
			const float bx = x + 76.f + i * width;
			const bool selected = count == 1 || i == m_Duration;
			Fill(bx, y + 43, width - 3, 20, selected ? 118 : 64, selected ? 79 : 51, 33);
			Fill(bx + 1, y + 44, width - 5, 18, selected ? 74 : 32, selected ? 48 : 30, selected ? 24 : 27);
			sprintf_s(text, count == 1 && m_Durations.size() > 1 ? "<  %d %s  >" : "%d %s",
				m_Durations[count == 1 ? m_Duration : i], VipText("days", "dias", "dias"));
			Line(bx, y + 45, text, width - 3, CLRDW_GOLD, TRUE);
		}
	}
	if (m_Plans.size() > 2)
	{
		Fill(x + Width - 104, y + 43, 90, 20, 61, 51, 39);
		Line(x + Width - 104, y + 45, m_PlanPage ? "Bronze / Prata" : VipText("Gold plan >", "Ver Ouro >", "Ver Oro >"), 90, CLRDW_GOLD);
	}

	if (shopList.empty())
		Line(x, y + 144, VipText("No VIP offers available", "Nenhum plano disponivel", "No hay planes disponibles"), Width, CLRDW_WHITE);

	const bool reviewing = CanPurchase(targetIndex);

	for (size_t column = 0; column < 2; ++column)
	{
		const size_t index = FindOffer(m_PlanPage * 2 + column);
		if (index >= shopList.size())
			continue;
		const auto& offer = shopList[index];
		const float cx = x + ColumnStart + column * ColumnWidth;
		const float cw = ColumnWidth - 9.f;
		const bool silver = offer.AccountLevel == 2;
		const bool selected = reviewing && index == targetIndex;
		const auto& metal = offer.AccountLevel == 1 ? Bronze : silver ? Silver : Gold;
		MetalFrame(cx, y + 70, cw, 194, metal);
		Fill(cx + 3, y + 73, cw - 6, 103, metal.shadowR / 2, metal.shadowG / 2, metal.shadowB / 2);
		KeyMedallion(cx + cw / 2, y + 126, metal);
		Fill(cx + 14, y + 82, cw / 2 - 45, 1, metal.r, metal.g, metal.b);
		Fill(cx + cw / 2 + 31, y + 82, cw / 2 - 45, 1, metal.r, metal.g, metal.b);
		if (selected)
			Fill(cx + 3, y + 73, 2, 188, metal.r, metal.g, metal.b);
		const char* rank = offer.AccountLevel == 1 ? "Bronze" : silver
			? VipText("Silver", "Prata", "Plata") : VipText("Gold", "Ouro", "Oro");
		sprintf_s(text, "VIP %d   %s", offer.AccountLevel, rank);
		Line(cx, y + 77, text, cw, silver ? CLRDW_WHITE : CLRDW_GOLD, TRUE);
		const float keyTile = 2.f + (offer.AccountLevel == 1 ? 0.f : silver ? 175.f : 351.f);
		glColor4f(1.f, 1.f, 1.f, 1.f);
		SEASON3B::RenderImageF(IMAGE_MEMBERSHIP_DATA, cx + (cw - 85.f) / 2.f, y + 89, 85, 72, keyTile, 2.f, 170.f, 149.f);

		Fill(cx + 8, y + 157, cw - 16, 17, metal.shadowR, metal.shadowG, metal.shadowB);
		sprintf_s(text, "XP +%d%%   /   Drop +%d%%", offer.CntExp, offer.CntDrop);
		Line(cx, y + 157, text, cw, CLRDW_WHITE, TRUE);
		if (offer.AccountLevel > 0 && offer.AccountLevel < 4)
		{
			const auto& rates = m_PlanRates[offer.AccountLevel];
			if (rates.zen >= 0)
			{
				sprintf_s(text, VipText("Zen factor  %d%%", "Fator de Zen  %d%%", "Factor Zen  %d%%"), rates.zen);
				Line(cx + 12, y + 180, text, 0, CLRDW_WHITE);
			}
			if (rates.reset >= 0)
			{
				sprintf_s(text, VipText("Reset  %d points", "Reset  %d pontos", "Reset  %d puntos"), rates.reset);
				Line(cx + 12, y + 197, text, 0, CLRDW_WHITE);
			}
			if (rates.chaos10 >= 0)
			{
				sprintf_s(text, "Chaos Machine +10   %d%%", rates.chaos10);
				Line(cx + 12, y + 214, text, 0, CLRDW_WHITE);
			}
		}
		const auto price = OfferPrice(offer);
		Fill(cx + 10, y + 234, cw - 20, 1, metal.r, metal.g, metal.b);
		Fill(cx + 11, y + 236, cw - 22, 22, metal.shadowR, metal.shadowG, metal.shadowB);
		Line(cx, y + 240, price.c_str(), cw, CLRDW_GOLD, TRUE);

		if (!reviewing)
		{
			const bool canBuy = CanPurchase(index);
			const bool over = canBuy && SEASON3B::CheckMouseIn(cx + 4, y + 277, cw - 8, 23);
			MetalFrame(cx + 4, y + 277, cw - 8, 23, metal);
			if (over)
				Fill(cx + 7, y + 281, cw - 14, 15, metal.shadowR, metal.shadowG, metal.shadowB);
			Line(cx + 4, y + 280, canBuy ? VipText("Review plan", "Escolher plano", "Elegir plan") :
				(account == offer.AccountLevel ? VipText("Current plan", "Plano atual", "Plan actual") :
					VipText("Unavailable", "Indisponivel", "No disponible")), cw - 8, CLRDW_GOLD, TRUE);
		}
	}
	if (reviewing)
	{
		const auto& offer = shopList[targetIndex];
		const auto price = OfferPrice(offer);
		Fill(x + 12, y + 269, Width - 24.f, 42, 45, 35, 24);
		sprintf_s(text, "VIP %d  |  %d %s  |  %s", offer.AccountLevel, offer.CntDays, VipText("days", "dias", "dias"), price.c_str());
		Line(x + 20, y + 269, text, Width - 40, CLRDW_GOLD, TRUE);
		Fill(x + 20, y + 286, 99, 19, 67, 55, 43);
		Fill(x + Width - 148, y + 286, 128, 19, 113, 69, 31);
		Line(x + 20, y + 287, VipText("Back", "Voltar", "Volver"), 99, CLRDW_WHITE);
		Line(x + Width - 148, y + 287, VipText("Confirm purchase", "Confirmar compra", "Confirmar compra"), 128, CLRDW_GOLD, TRUE);
	}
	DisableAlphaBlend();
	return true;
}

bool SEASON3B::CNewUIPurcharseVip::Update() { return true; }
float SEASON3B::CNewUIPurcharseVip::GetLayerDepth() { return 10.0f; }
void SEASON3B::CNewUIPurcharseVip::OpenningProcess() { m_Duration = 0; m_PlanPage = 0; targetIndex = shopList.size(); }
void SEASON3B::CNewUIPurcharseVip::ClosingProcess() { targetIndex = shopList.size(); }
