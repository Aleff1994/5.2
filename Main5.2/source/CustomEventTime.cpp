#include "stdafx.h"
#include "CustomEventTime.h"
#include "CGMInvasionManager.h"
#include "CBInterface.h"
#include "Util.h"
#include "TextClien.h"
#include "NewUISystem.h"
#include "UIControls.h"
#include "ZzzTexture.h"

#include "wsclientinline.h"

using namespace SEASON3B;


CCustomEventTime* CCustomEventTime::Instance()
{
	static CCustomEventTime s_Instance;
	return &s_Instance;
}


CCustomEventTime::CCustomEventTime()
{
}

void CCustomEventTime::Init()
{
	m_SelectedEventRow = 0;
	this->mNewDataEventTime.clear();
	this->MaxListData = 0;
	this->count = 0;
	this->EventTimeLoad = 0;
	this->EventTimeEnable = 0;
	this->Page = 0;
	this->Category = 0;
	this->Arena = 0;
}


void CCustomEventTime::Load(CUSTOM_EVENT_INFO* info) // OK
{
	for (int n = 0; n < MAX_EVENTTIME; n++)
	{
		this->SetInfo(info[n]);
	}
}

void CCustomEventTime::SetInfo(CUSTOM_EVENT_INFO info) // OK
{
	if (info.Index < 0 || info.Index >= MAX_EVENTTIME)
	{
		return;
	}

	this->m_CustomEventInfo[info.Index] = info;
}

void CCustomEventTime::ClearCustomEventTime() // OK
{
	for (int n = 0; n < MAX_EVENTTIME; n++)
	{
		gCustomEventTime[n].time = -1;
	}
	this->count = 0;
	this->EventTimeEnable = 0;
}
void CCustomEventTime::OpenTestWindow(int Page)
{
	gInterface->Data[eWindowEventTime].OnShow = true;

	m_LastEventRequest = GetTickCount();
	PMSG_CUSTOM_EVENTTIME_SEND pMsg;

	pMsg.header.set(0xF3, 0xE8, sizeof(pMsg));

	pMsg.Page = Page;
	pMsg.Category = Category;

	DataSend((BYTE*)&pMsg, pMsg.header.size);

};
void CCustomEventTime::OnOffWindow() // OK
{
	gInterface->Data[eWindowEventTime].OpenClose();
	if (gInterface->Data[eWindowEventTime].OnShow)
	{
		m_SelectedEventRow = 0;
		g_CustomEventTime->ClearCustomEventTime();
		Page = 0;
		g_CustomEventTime->OpenTestWindow();
	}
}
void CCustomEventTime::GCReqEventTime(PMSG_CUSTOM_EVENTTIME_RECV* lpMsg) // OK
{
	this->count = lpMsg->count;
	this->mNewDataEventTime.clear();
	this->MaxListData = lpMsg->MaxList;
	for (int n = 0; n < lpMsg->count; n++)
	{
		CUSTOM_EVENTTIME_DATA* lpInfo = (CUSTOM_EVENTTIME_DATA*)(((BYTE*)lpMsg) + sizeof(PMSG_CUSTOM_EVENTTIME_RECV) + (sizeof(CUSTOM_EVENTTIME_DATA) * n));

		//this->gCustomEventTime[n].index = lpInfo->index;
		//this->gCustomEventTime[n].time = lpInfo->time;
		//g_Console.AddMessage(1, "Debug %d (%d) %s Max %d", lpInfo->index, lpInfo->time, lpInfo->NameEvent, this->MaxListData);
		if (lpInfo->time >= 0)
			this->mNewDataEventTime.push_back(*lpInfo);
		//if (this->gCustomEventTime[n].index >= 28 && this->gCustomEventTime[n].time != -1) this->Arena = 1;
	}

	m_LastEventResponse = GetTickCount();
	this->EventTimeEnable = 1;
}

namespace
{
	constexpr int RowsPerPage = 12;
	constexpr DWORD GoldText = 0xF1D391FF;
	constexpr DWORD BodyText = 0xE9E2D2FF;
	constexpr DWORD MutedText = 0xBDB3A2FF;

	void FormatEventStatus(int time, DWORD elapsed, char (&out)[24])
	{
		if (time == 0)
		{
			strcpy_s(out, "Ativo");
			return;
		}

		const int remaining = (std::max)(1, time - static_cast<int>(elapsed));
		if (remaining >= 86400)
			sprintf_s(out, "%d d %02d h", remaining / 86400, remaining / 3600 % 24);
		else
			sprintf_s(out, "%02d:%02d:%02d", remaining / 3600, remaining / 60 % 60, remaining % 60);
	}

	void AgendaFill(float x, float y, float w, float h, float r, float g, float b)
	{
		gInterface->DrawBarForm(x, y, w, h, r, g, b, 1.f);
	}

	void DrawAgendaArtworkFrame(float x, float y, float width, float height)
	{
		AgendaFill(x, y, width, height, .27f, .28f, .30f);
		AgendaFill(x + 1, y + 1, width - 2, height - 2, .58f, .60f, .63f);
		AgendaFill(x + 2, y + 2, width - 4, height - 4, .18f, .19f, .22f);
		AgendaFill(x + 3, y + 3, width - 6, height - 6, .067f, .073f, .087f);

		for (int corner = 0; corner < 4; ++corner)
		{
			const float left = corner & 1 ? x + width - 11.f : x;
			const float top = corner & 2 ? y + height - 11.f : y;
			AgendaFill(left, top + (corner & 2 ? 9.f : 0.f), 11.f, 2.f, .73f, .75f, .78f);
			AgendaFill(left + (corner & 1 ? 9.f : 0.f), top, 2.f, 11.f, .73f, .75f, .78f);
		}
	}

	bool AgendaButton(float x, float y, float width, const char* label, bool active, bool enabled = true)
	{
		const bool hover = enabled && SEASON3B::CheckMouseIn(x, y, width, 19.f);
		AgendaFill(x, y, width, 19.f, .37f, .29f, .18f);
		AgendaFill(x + 1, y + 1, width - 2, 17, active || hover ? .27f : .13f, active || hover ? .18f : .13f, .10f);
		TextDraw(g_hFontBold, x, y + 5, enabled ? GoldText : MutedText, 0, width, 0, 3, "%s", label);
		return hover && SEASON3B::IsRelease(VK_LBUTTON);
	}

	const char* ArtworkFor(const char* name)
	{
		struct Art { const char* name; const char* file; };
		static const Art art[] = {
			{"Blood Castle", "bloodcastle"}, {"Devil Square", "devilsquare"},
			{"Chaos Castle", "chaoscastle"}, {"Illus", "IllusionTemple"},
			{"Kundun", "kundun"}, {"Erohim", "ordeal"}, {"Hydra", "atlans"},
			{"Zaikan", "tarcan"}, {"Phoenix", "Icarus"}, {"Moss", "Elbeland"},
			{"Golden Dragon", "lorencia"}, {"Red Dragon", "lorencia"},
			{"Skeleton King", "lorencia"}, {"White Wizard", "lorencia"}
		};
		for (const auto& entry : art)
			if (_strnicmp(name, entry.name, strlen(entry.name)) == 0)
				return entry.file;
		return nullptr;
	}

	const char* SceneFor(const char* name)
	{
		struct Entry { const char* name; const char* file; };
		static const Entry scenes[] = {
			{"Blood Castle", "BloodCastle"}, {"Devil Square", "DevilSquare"},
			{"Chaos Castle", "ChaosCastle"}, {"Illus", "IllusionTample"},
			{"Moss", "Moss"}, {"Doppel", "DoubleGoer"}, {"Double Goer", "DoubleGoer"},
			{"Gaion", "Gaion"}, {"Empire Guardian", "Gaion"},
			{"Battle Royale Group", "BattleRoyaleGroup"}, {"Battle Royale", "BattleRoyale"}
		};
		for (const auto& entry : scenes)
			if (_strnicmp(name, entry.name, strlen(entry.name)) == 0)
				return entry.file;
		return nullptr;
	}

	auto* LoadAgendaTexture(const char* path)
	{
		static std::string loaded;
		static GLuint textureNumber = 0;
		auto* art = Bitmaps.FindTexture(IMAGE_EVENT_AGENDA_PANEL);
		if (loaded != path || (textureNumber && (!art || art->TextureNumber != textureNumber)))
		{
			DeleteBitmap(IMAGE_EVENT_AGENDA_PANEL, true);
			loaded = path;
			LoadBitmap(path, IMAGE_EVENT_AGENDA_PANEL, GL_LINEAR, GL_CLAMP_TO_EDGE, false);
			art = Bitmaps.FindTexture(IMAGE_EVENT_AGENDA_PANEL);
			textureNumber = art ? art->TextureNumber : 0;
		}
		return textureNumber ? art : nullptr;

	}

	void DrawEventArtwork(const char* name, float x, float y, float w, float h)
	{
		const char* file = ArtworkFor(name);
		char path[128];
		if (const char* scene = SceneFor(name))
			sprintf_s(path, "Interface\\Custom\\AgendaScenes\\%s.tga", scene);
		else if (file)
			sprintf_s(path, "Local\\Por\\ImgsMapName\\%s.tga", file);
		else
			strcpy_s(path, "Logo\\Loading02.jpg");

		auto* art = LoadAgendaTexture(path);
		if (!art)
			return;

		const float textureWidth = static_cast<float>(art->output_width);
		const float textureHeight = static_cast<float>(art->output_height);
		if (textureWidth <= 0.f || textureHeight <= 0.f)
			return;

		const float scale = fminf((w - 16.f) / textureWidth, h / textureHeight);
		const float width = textureWidth * scale, height = textureHeight * scale;
		EnableAlphaTest(false);
		glColor4f(1, 1, 1, 1);
		SEASON3B::RenderImageF(IMAGE_EVENT_AGENDA_PANEL, x + (w - width) / 2, y + (h - height) / 2,
			width, height, 0.f, 0.f, textureWidth, textureHeight);
	}

}

void CCustomEventTime::DrawEventTimePanelWindow()
{
	auto& window = gInterface->Data[eWindowEventTime];
	if (!window.OnShow)
		return;

	const float width = 450.f;
	const float height = 320.f;
	if (!window.FirstLoad || window.Width != width || window.Height != height)
	{
		window.Width = width;
		window.Height = height;
		window.X = (MAX_WIN_WIDTH - width) / 2.f;
		window.Y = 74.f;
		window.FirstLoad = true;
	}
	if (window.AllowMove)
		gInterface->SyncMoveWindow(eWindowEventTime);

	const float x = window.X, y = window.Y;
	window.Hover = SEASON3B::CheckMouseIn(x, y, width, height);
	if (window.Hover)
		gInterface->SetBlockCur(TRUE);

	const bool classic = gmProtect->LookAndFeel == 1 || gmProtect->LookAndFeel == 2;
	const bool flat = gmProtect->LookAndFeel == 0 || gmProtect->LookAndFeel == 4 || gmProtect->LookAndFeel == 6;
	const char* frame = "Interface\\Custom\\EventAgendaPanel.tga";
	switch (gmProtect->LookAndFeel)
	{
	case 0: case 4: frame = "Interface\\Look-4\\ActiveInvasion\\EventAgendaPanelPegasus.tga"; break;
	case 1: case 2: frame = "Interface\\Custom\\Look-Classic\\EventAgendaPanelClassic.tga"; break;
	case 6: frame = "Interface\\Custom\\Look-6\\EventAgendaPanel.tga"; break;
	}
	LoadAgendaTexture(frame);
	SEASON3B::RenderImageF(IMAGE_EVENT_AGENDA_PANEL, x, y, width, height, 0.f, 0.f, 512.f, 512.f);

	const float titleY = y + (classic ? 15.f : flat ? 13.f : 34.f);
	TextDraw(g_hFontBold, x + 40.f, titleY, GoldText, 0, width - 80.f, 0, 3, "AGENDA");
	const float closeX = x + (classic ? 421.9f : flat ? 425.f : 402.5f) - 10.f;
	const float closeY = y + (classic ? 21.f : flat ? 15.f : 39.5f) - 9.f;
	if (flat)
	{
		AgendaFill(closeX, closeY, 20.f, 18.f, .43f, .30f, .16f);
		AgendaFill(closeX + 1.f, closeY + 1.f, 18.f, 16.f, .22f, .07f, .06f);
	}
	const bool closeHover = SEASON3B::CheckMouseIn(closeX, closeY, 20.f, 18.f);
	TextDraw(g_hFontBold, closeX, closeY + 4.f, closeHover ? 0xFFFFFFFF : GoldText, 0, 20.f, 0, 3, "X");

	const DWORD now = GetTickCount();
	const bool click = (GetKeyState(VK_LBUTTON) & 0x8000) && now - window.EventTick > 350;
	if (closeHover && click)
	{
		window.EventTick = now;
		window.Close();
		gInterface->SetBlockCurDelay(500);
		PlayBuffer(25, 0, 0);
		return;
	}

	const float innerX = x + (flat ? 12.f : 29.f);
	const float innerWidth = width - (flat ? 24.f : 58.f);
	const float tabY = y + (classic ? 41.f : flat ? 35.f : 58.f);
	const float tabWidth = (innerWidth - 4.f) / 2.f;
	int newCategory = Category;
	if (AgendaButton(innerX, tabY, tabWidth, "EVENTOS", Category == 0))
		newCategory = 0;
	if (AgendaButton(innerX + tabWidth + 4.f, tabY, tabWidth, "INVASOES", Category == 1))
		newCategory = 1;
	if (newCategory != Category)
	{
		Category = newCategory;
		Page = 0;
		m_SelectedEventRow = 0;
		ClearCustomEventTime();
		OpenTestWindow(0);
	}

	if (now - m_LastEventRequest >= 5000)
		OpenTestWindow(Page);

	const int pages = (std::max)(1, (MaxListData + RowsPerPage - 1) / RowsPerPage);
	const float headerY = y + (classic ? 76.f : flat ? 63.f : 79.f);
	const float bottom = y + (classic ? 263.f : flat ? 268.f : 273.f);
	const float headerHeight = 20.f;
	const float rowsY = headerY + headerHeight;
	const float rowHeight = (bottom - rowsY) / RowsPerPage;
	const float listWidth = innerWidth * .63f;
	const float nameWidth = listWidth * .45f;
	const float serverWidth = listWidth * .27f;
	const float timeWidth = listWidth - nameWidth - serverWidth;
	const float detailX = innerX + listWidth + 5.f;
	const float detailWidth = innerWidth - listWidth - 5.f;
	const float detailHeight = bottom - headerY;

	AgendaFill(innerX, headerY, listWidth, detailHeight, .39f, .29f, .17f);
	AgendaFill(innerX + 1.f, headerY + 1.f, listWidth - 2.f, detailHeight - 2.f, .045f, .047f, .052f);
	AgendaFill(innerX + 1.f, headerY + 1.f, listWidth - 2.f, headerHeight - 2.f, .17f, .125f, .075f);
	TextDraw(g_hFontBold, innerX + 5.f, headerY + 6.f, GoldText, 0, nameWidth - 5.f, 0, 1, Category == 1 ? "INVASAO" : "EVENTO");
	TextDraw(g_hFontBold, innerX + nameWidth, headerY + 6.f, GoldText, 0, serverWidth, 0, 3, "SERVIDOR");
	TextDraw(g_hFontBold, innerX + nameWidth + serverWidth, headerY + 6.f, GoldText, 0, timeWidth, 0, 3, "TEMPO");

	const DWORD elapsed = (now - m_LastEventResponse) / 1000;
	const int visible = EventTimeEnable ? (std::min)(RowsPerPage, static_cast<int>(mNewDataEventTime.size())) : 0;
	if (m_SelectedEventRow < 0 || m_SelectedEventRow >= visible)
		m_SelectedEventRow = 0;
	for (int i = 0; i < visible; ++i)
	{
		const auto& event = mNewDataEventTime[i];
		const float rowY = rowsY + i * rowHeight;
		const bool hover = SEASON3B::CheckMouseIn(innerX + 1.f, rowY, listWidth - 2.f, rowHeight);
		if (hover)
			m_SelectedEventRow = i;
		const bool selected = i == m_SelectedEventRow;
		const bool active = event.time == 0;
		const bool soon = event.time > 0 && (std::max)(1, event.time - static_cast<int>(elapsed)) < 300;
		const float shade = i % 2 ? .095f : .068f;
		AgendaFill(innerX + 1.f, rowY, listWidth - 2.f, rowHeight - 1.f,
			selected ? .25f : active ? .065f : shade,
			selected ? .18f : active ? .18f : shade,
			selected ? .09f : active ? .10f : shade + .01f);
		if (selected)
			AgendaFill(innerX + 1.f, rowY, 2.f, rowHeight - 1.f, .85f, .60f, .23f);
		const char* location = event.DesString;
		if (_stricmp(location, "Sub_1") == 0) location = "Servidor 1";
		else if (_stricmp(location, "Sub_2") == 0) location = "Servidor 2";
		else if (_stricmp(location, "Sub_3") == 0) location = "Servidor 3";
		char status[24];
		FormatEventStatus(event.time, elapsed, status);
		const float textY = rowY + (rowHeight - 8.f) / 2.f;
		TextDraw(selected ? g_hFontBold : g_hFont, innerX + 5.f, textY, selected ? GoldText : BodyText, 0, nameWidth - 7.f, 0, 1, "%s", event.NameEvent);
		TextDraw(g_hFont, innerX + nameWidth, textY, MutedText, 0, serverWidth, 0, 3, "%s", location);
		TextDraw(active || soon ? g_hFontBold : g_hFont, innerX + nameWidth + serverWidth, textY,
			active ? 0x94E1A8FF : soon ? 0xFFC66BFF : BodyText, 0, timeWidth, 0, 3, "%s", status);
	}

	AgendaFill(detailX, headerY, detailWidth, detailHeight, .39f, .29f, .17f);
	AgendaFill(detailX + 1.f, headerY + 1.f, detailWidth - 2.f, detailHeight - 2.f, .045f, .047f, .052f);
	AgendaFill(detailX + 1.f, headerY + 1.f, detailWidth - 2.f, headerHeight - 2.f, .17f, .125f, .075f);
	if (visible > 0)
	{
		const auto& selected = mNewDataEventTime[m_SelectedEventRow];
		TextDraw(g_hFontBold, detailX + 3.f, headerY + 6.f, GoldText, 0, detailWidth - 6.f, 0, 3, "%s", selected.NameEvent);
		const float modelY = rowsY + 4.f;
		const float modelHeight = bottom - modelY - 26.f;
		if (Category == 1)
		{
			const int bossClass = selected.NumberGate <= -2 && selected.NumberGate >= -1025 ? -selected.NumberGate - 2 : -1;
			if (!GMInvasionManager->RenderAgendaBoss(bossClass, selected.NameEvent, detailX + 5.f, modelY, detailWidth - 10.f, modelHeight))
				TextDraw(g_hFont, detailX + 3.f, modelY + modelHeight / 2.f, MutedText, 0, detailWidth - 6.f, 0, 3, "Sem modelo");
		}
		else
		{
			DrawAgendaArtworkFrame(detailX + 8.f, modelY, detailWidth - 16.f, modelHeight);
			DrawEventArtwork(selected.NameEvent, detailX + 11.f, modelY + 3.f, detailWidth - 22.f, modelHeight - 6.f);
		}
		char status[24];
		FormatEventStatus(selected.time, elapsed, status);
		AgendaFill(detailX + 2.f, bottom - 22.f, detailWidth - 4.f, 20.f, .12f, .09f, .055f);
		TextDraw(g_hFontBold, detailX + 3.f, bottom - 16.f, selected.time == 0 ? 0x94E1A8FF : GoldText, 0, detailWidth - 6.f, 0, 3, "%s", status);
	}
	else
	{
		TextDraw(g_hFont, innerX + 3.f, rowsY + 55.f, MutedText, 0, listWidth - 6.f, 0, 3,
			EventTimeEnable ? "Nenhum evento habilitado" : "Carregando...");
	}

	const float footerCenter = y + (classic ? 290.6f : flat ? 294.f : 294.4f);
	const float prevCenter = x + (classic ? 136.2f : flat ? 30.f : 51.f);
	const float nextCenter = x + (classic ? 315.5f : flat ? 420.f : 398.f);
	const float arrowWidth = classic ? 40.f : flat ? 28.f : 31.f;
	const float arrowY = footerCenter - 10.f;
	const bool prevHover = Page > 0 && SEASON3B::CheckMouseIn(prevCenter - arrowWidth / 2.f, arrowY, arrowWidth, 20.f);
	const bool nextHover = Page + 1 < pages && SEASON3B::CheckMouseIn(nextCenter - arrowWidth / 2.f, arrowY, arrowWidth, 20.f);
	if (flat)
	{
		AgendaFill(prevCenter - arrowWidth / 2.f, arrowY, arrowWidth, 20.f, .17f, .13f, .09f);
		AgendaFill(nextCenter - arrowWidth / 2.f, arrowY, arrowWidth, 20.f, .17f, .13f, .09f);
	}
	TextDraw(g_hFontBold, prevCenter - arrowWidth / 2.f, arrowY + 6.f, Page > 0 ? GoldText : MutedText, 0, arrowWidth, 0, 3, "<");
	TextDraw(g_hFontBold, nextCenter - arrowWidth / 2.f, arrowY + 6.f, Page + 1 < pages ? GoldText : MutedText, 0, arrowWidth, 0, 3, ">");
	AgendaFill(x + 165.f, footerCenter - 8.f, width - 330.f, 16.f, .075f, .065f, .055f);
	TextDraw(g_hFont, x + 165.f, footerCenter - 4.f, GoldText, 0, width - 330.f, 0, 3, "Pagina %d de %d", Page + 1, pages);

	if (click && (prevHover || nextHover))
	{
		window.EventTick = now;
		Page += nextHover ? 1 : -1;
		m_SelectedEventRow = 0;
		ClearCustomEventTime();
		OpenTestWindow(Page);
		gInterface->SetBlockCurDelay(500);
		PlayBuffer(25, 0, 0);
	}
}
