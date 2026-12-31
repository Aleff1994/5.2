// NewUIGuildMakeWindow.cpp: implementation of the CNewUIGuildMakeWindow class.
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "NewUIGuildMakeWindow.h"
#include "NewUIManager.h"
#include "NewUICommonMessageBox.h"
#include "DSPlaySound.h"
#include "wsclientinline.h"
#include "ZzzInterface.h"
#include "ZzzInventory.h"
#include "CGMProtect.h"
#include "GuildPng.h"
#include <commdlg.h>
#include <future>
#include <thread>
#pragma comment(lib, "comdlg32.lib")
#include "Local.h"

extern MARK_t		GuildMark[MAX_MARKS];
extern int			SelectMarkColor;

namespace
{
	BOOL IsGuildName( const char* szName )
	{
		if( strlen( szName ) >= 4 )
			return TRUE;
		else
			return FALSE;
	}
	
	BOOL IsGuildMark()
	{
		BOOL bDraw = FALSE;

		for( int i=0;i<64;i++ )
		{
			if( GuildMark[MARK_EDIT].Mark[i] != 0 )
				return TRUE;
		}
		
		return FALSE;
	}

	
	using namespace SEASON3B;
	bool UseGuildPng() { return gmProtect->LookAndFeel == 2; }

	struct MarkEditor
	{
		BYTE last[64] = {};
		bool canUndo = false;
		bool drawing = false;
		bool imported = false;
		bool loading = false;
		const char* status = "O jogo reduz o PNG para 8 x 8 px.";
		void Remember()
		{
			memcpy(last, GuildMark[MARK_EDIT].Mark, 64);
			canUndo = true;
		}
	} editor;

	// Only the UI thread reads the current guild or changes its 8x8 mark.
	struct PngSelection
	{
		BYTE pixels[64] = {};
		GuildPng::Result result = GuildPng::Result::Invalid;
		bool cancelled = false;
	};

	PngSelection PickGuildPng(HWND window)
	{
		PngSelection selected;
		wchar_t path[MAX_PATH] = {};
		wchar_t folder[MAX_PATH] = {};
		const DWORD size = GetModuleFileNameW(nullptr, folder, MAX_PATH);
		wchar_t* slash = size && size < MAX_PATH ? wcsrchr(folder, L'\\') : nullptr;
		if (slash && slash - folder + 10 < MAX_PATH)
			wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - folder), L"Brasoes");
		else
			folder[0] = 0;

		OPENFILENAMEW dialog = {};
		dialog.lStructSize = sizeof(dialog);
		dialog.hwndOwner = window;
		dialog.lpstrTitle = L"Escolher PNG da guild - recomendado 128 x 128 px";
		dialog.lpstrFilter = L"Imagem PNG (*.png)\0*.png\0";
		dialog.lpstrFile = path;
		dialog.nMaxFile = MAX_PATH;
		dialog.lpstrInitialDir = folder;
		dialog.Flags = OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
			OFN_EXPLORER | OFN_HIDEREADONLY | OFN_DONTADDTORECENT;
		// The game uses a software pointer. Keep the system arrow on this UI thread.
		int changes = 0;
		do { ++changes; } while (ShowCursor(TRUE) < 0);
		SetCursor(LoadCursor(nullptr, IDC_ARROW));
		const BOOL picked = GetOpenFileNameW(&dialog);
		selected.cancelled = !picked && CommDlgExtendedError() == 0;
		while (changes-- > 0) ShowCursor(FALSE);
		if (picked) selected.result = GuildPng::Load(path, selected.pixels);
		return selected;
	}

	void ApplyGuildPng(const PngSelection& selected)
	{
		if (selected.cancelled)
		{
			editor.status = "Imagem mantida.";
			return;
		}
		switch (selected.result)
		{
		case GuildPng::Result::Ok:
			editor.Remember();
			memcpy(GuildMark[MARK_EDIT].Mark, selected.pixels, sizeof(selected.pixels));
			editor.imported = true;
			editor.status = "PNG aplicado. Confira na grade.";
			break;
		case GuildPng::Result::TooLarge: editor.status = "Limite de 4096 x 4096 px."; break;
		case GuildPng::Result::Empty: editor.status = "PNG sem pixels visiveis."; break;
		default: editor.status = "Erro ao abrir o PNG."; break;
		}
	}

	// Releasing a promise's future never joins the worker when the editor closes.
	std::future<PngSelection> selection;
	bool PollGuildPng(HWND window)
	{
		if (!selection.valid())
		{
			if (MouseLButton) return true;
			if (GetCapture() == window) ReleaseCapture();
			try
			{
				std::packaged_task<PngSelection()> task([window]() {
					const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
					if (FAILED(hr)) return PngSelection{};
					struct ComSession { ~ComSession() { CoUninitialize(); } } session;
					return PickGuildPng(window);
				});
				selection = task.get_future();
				std::thread(std::move(task)).detach();
				return true;
			}
			catch (...)
			{
				selection = {};
				editor.loading = false;
				editor.status = "Erro ao abrir o seletor.";
				return true;
			}
		}
		if (selection.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
			return true;
		try { ApplyGuildPng(selection.get()); }
		catch (...) { editor.status = "Erro ao ler a imagem."; }
		editor.loading = editor.drawing = false;
		MouseLButton = MouseLButtonPush = MouseLButtonPop = false;
		MouseRButton = MouseRButtonPush = MouseRButtonPop = false;
		return true;
	}


	struct MarkButton
	{
		int x, y, width;
		const char* label;
	};
	const MarkButton markButtons[] = {
		{14, 305, 79, "Desenhar"}, {97, 305, 79, "Abrir PNG"},
		{14, 330, 79, "Desfazer"}, {97, 330, 79, "Limpar"}
	};

	bool UpdateMarkTools(int x, int y, HWND window)
	{
		if (editor.loading) return PollGuildPng(window);
		if (!MouseLButton && !MouseRButton) editor.drawing = false;
		if (MouseLButtonPush)
		{
			for (int i = 0; i < 4; ++i)
			{
				const MarkButton& b = markButtons[i];
				if (!CheckMouseIn(x + b.x, y + b.y, b.width, 22)) continue;
				MouseLButtonPush = false;
				if ((i == 2 && !editor.canUndo) || (i == 3 && !IsGuildMark())) return true;
				PlayBuffer(SOUND_CLICK01);
				switch (i)
				{
				case 0:
					editor.imported = false;
					editor.status = "Direito apaga. Esquerdo pinta.";
					if (SelectMarkColor == 0) SelectMarkColor = 6;
					break;
				case 1:
					editor.loading = true;
					editor.status = "Escolha um arquivo PNG...";
					break;
				case 2:
					if (editor.canUndo)
					{
						memcpy(GuildMark[MARK_EDIT].Mark, editor.last, 64);
						editor.canUndo = false;
						editor.status = "Alteracao desfeita.";
					}
					break;
				case 3:
					if (IsGuildMark())
					{
						editor.Remember();
						memset(GuildMark[MARK_EDIT].Mark, 0, 64);
						editor.imported = false;
						editor.status = "Grade limpa.";
					}
					break;
				}
				return true;
			}
		}
		if ((MouseLButton || MouseRButton) && !editor.drawing && CheckMouseIn(x + 50, y + 100, 120, 120))
		{
			editor.Remember();
			editor.drawing = true;
			editor.imported = false;
			editor.status = "Desenho manual - 8 x 8";
		}
		return false;
	}

	void RenderMarkTools(int x, int y)
	{
		const HFONT savedFont = g_pRenderText->GetFont();
		const DWORD savedText = g_pRenderText->GetTextColor();
		const DWORD savedBg = g_pRenderText->GetBgColor();
		g_pRenderText->SetBgColor(0);
		g_pRenderText->SetFont(g_hFont);
		int hoverIndex = -1;
		for (int i = 0; i < 4; ++i)
		{
			const MarkButton& b = markButtons[i];
			const bool selected = (i == 0 && !editor.imported) || (i == 1 && editor.imported);
			const bool hover = CheckMouseIn(x + b.x, y + b.y, b.width, 22);
			if (hover) hoverIndex = i;
			const bool disabled = editor.loading || (i == 2 && !editor.canUndo) || (i == 3 && !IsGuildMark());
			const bool down = !disabled && hover && MouseLButton;
			const int frame = down ? 2 : hover && !disabled ? 1 : 0;
			const DWORD tint = disabled ? RGBA(145,145,145,255) : RGBA(255,255,255,255);
			RenderImage(CNewUIGuildMakeWindow::IMAGE_GUILDMAKE_MAKEBUTTON,
				x + b.x, y + b.y, b.width, 22, 0.5f/128.f, (29.f * frame + .5f)/128.f, 107.f/128.f, 28.f/128.f, tint);
			if (selected && !disabled)
				RenderGoldRect(x + b.x + 1, y + b.y + 1, b.width - 3, 19);
			g_pRenderText->SetFont(g_hFontBold);
			g_pRenderText->SetTextColor(disabled ? 148 : 255, disabled ? 144 : hover ? 252 : 219, disabled ? 138 : hover ? 216 : 145, 255);
			const char* label = i == 1 && editor.loading ? "Abrindo..." : b.label;
			g_pRenderText->RenderText(x + b.x, y + b.y + (down ? 1 : 0), label, b.width, 22, RT3_SORT_CENTER);
		}
		g_pRenderText->SetFont(g_hFont);
		g_pRenderText->SetTextColor(233, 218, 180, 255);
		const char* hint = editor.status;
		if (!editor.loading && hoverIndex == 1)
			hint = "PNG de ate 4096 x 4096 px.";
		g_pRenderText->RenderText(x + 6, y + 356, hint, 178, 19, RT3_SORT_CENTER);
		g_pRenderText->SetFont(savedFont);
		g_pRenderText->SetTextColor(savedText);
		g_pRenderText->SetBgColor(savedBg);
	}

	void UpdateEditGuildMark( int iPos_x, int iPos_y )
	{
		int i, j;
		float x, y;
		Hero->Object.Angle[2] = 90.f + 22.5f;
		for( i=0 ; i<8 ; ++i )
		{
			for( j=0; j<8 ; ++j )
			{
				x = iPos_x + j*15 + 50;
				y = iPos_y + i*15 + 100;
				if( MouseX>=x && MouseX<x+15 && MouseY>=y && MouseY<y+15 )
				{
					if( MouseLButton )
						GuildMark[MARK_EDIT].Mark[i*8+j] = SelectMarkColor;
					if( MouseRButton )
						GuildMark[MARK_EDIT].Mark[i*8+j] = 0;
				}
			}
		}
		for( i=0 ; i<2 ; ++i )
		{
			for( j=0 ; j<8 ; ++j )
			{
				x = iPos_x + j*20 + 15;
				y = iPos_y + i*20 + 260;
				if( MouseX>=x && MouseX<x+20 && MouseY>=y && MouseY<y+20 )
				{
					if( MouseLButtonPush )
					{
						MouseLButtonPush = FALSE;
						PlayBuffer( SOUND_CLICK01 );
						SelectMarkColor = i*8 + j;
					}
				}
			}
		}
	}

	void RenderEditGuildMark( int iPos_x, int iPos_y )
	{
		int i, j;
		float x, y;
		for( i=0 ; i<8 ; ++i )
		{
			for( j=0 ; j<8 ; ++j )
			{
				x = (float)iPos_x + j*15 + 50;
				y = (float)iPos_y + i*15 + 100;
				RenderGuildColor( x+1, y+1, 13, 13, GuildMark[MARK_EDIT].Mark[i*8+j] );
			}
		}
		for( i=0 ; i<2 ; ++i )
		{
			for( j=0 ; j<8 ; ++j )
			{
				x = (float)iPos_x + j*20 + 15;
				y = (float)iPos_y + i*20 + 260;
				RenderGuildColor( x+1, y+1, 18, 18, i*8+j );
			}
		}
		x = (float)iPos_x + 15;
		y = (float)iPos_y + 230;
		RenderGuildColor( x+1, y+1, 23, 23, SelectMarkColor );

		g_pRenderText->SetFont(g_hFont);
		g_pRenderText->SetTextColor(230, 230, 230, 255);
		g_pRenderText->SetBgColor(0, 0, 0, 0);
		if (UseGuildPng())
		{
			g_pRenderText->SetTextColor(255, 221, 147, 255);
			g_pRenderText->RenderText(iPos_x+43, iPos_y+228, "PNG ideal: 128 x 128 px", 137, 14, RT3_SORT_CENTER);
			g_pRenderText->RenderText(iPos_x+43, iPos_y+241, "Prefira fundo transparente.", 137, 15, RT3_SORT_CENTER);
			return;
		}
		g_pRenderText->RenderText(iPos_x+50, iPos_y+230, GlobalText[183]);
		g_pRenderText->RenderText(iPos_x+50, iPos_y+245, GlobalText[184]);
	}

	/*void RenderGoldRect(float x, float y, float sx, float sy, int fill = 0)
	{
		switch (fill)
		{
		case 1:
			glColor4ub(146, 144, 141, 200);
			RenderColor(x, y, sx, sy);
			EndRenderColor();
			break;
		};

		RenderBitmap(BITMAP_INVENTORY+19, x, y, sx, 2,10/256.f, 5/16.f, 170.f/256.f, 2.f/16.f);
		RenderBitmap(BITMAP_INVENTORY+19, x, y + sy, sx + 1, 2,	10/256.f, 5/16.f, 170.f/256.f, 2.f/16.f);
		RenderBitmap(BITMAP_INVENTORY, x, y, 2, sy,	1.f/256.f, 5/16.f, 2.f/256.f, 125.f/256.f);
		RenderBitmap(BITMAP_INVENTORY, x + sx, y, 2, sy, 1.f/256.f, 5/16.f, 2.f/256.f, 125.f/256.f);
	}*/

	void RenderText( char* text, int x, int y, int sx, int sy, DWORD color, DWORD backcolor, int sort )
	{
		g_pRenderText->SetFont(g_hFont);

		DWORD backuptextcolor = g_pRenderText->GetTextColor();
		DWORD backuptextbackcolor = g_pRenderText->GetBgColor();

		g_pRenderText->SetTextColor(color);
		g_pRenderText->SetBgColor(backcolor);
		g_pRenderText->RenderText(x, y, text, sx, sy, sort);

		g_pRenderText->SetTextColor(backuptextcolor);
		g_pRenderText->SetBgColor(backuptextbackcolor);
	}
};

using namespace SEASON3B;

CNewUIGuildMakeWindow::CNewUIGuildMakeWindow() : m_pNewUIMng(NULL), m_EditBox(NULL), m_Button(NULL),
 m_GuildMakeState( GUILDMAKE_INFO )
{

}

CNewUIGuildMakeWindow::~CNewUIGuildMakeWindow()
{
	Release();
}

bool CNewUIGuildMakeWindow::Create(CNewUIManager* pNewUIMng, int x, int y)
{
	if(NULL == pNewUIMng)
		return false;

	LoadImages();
	m_pNewUIMng = pNewUIMng;
	m_pNewUIMng->AddUIObj(SEASON3B::INTERFACE_NPCGUILDMASTER, this);
	SetPos(x, y);

	m_EditBox = new CUITextInputBox;
	m_EditBox->Init(gwinhandle->GethWnd(), 200, 14, MAXGUILDNAME);
	m_EditBox->SetPosition(m_Pos.x+50, m_Pos.y+66);
	m_EditBox->SetTextColor(255, 255, 230, 210);
	m_EditBox->SetBackColor(0, 0, 0, 25);
	m_EditBox->SetFont(g_hFont);
	m_EditBox->SetState(UISTATE_NORMAL);
	m_EditBox->SetOption(UIOPTION_NOLOCALIZEDCHARACTERS);

	m_Button = new CNewUIButton[GUILDMAKEBUTTON_COUNT];

	for( int i = 0; i < GUILDMAKEBUTTON_COUNT; ++i )
	{
		if( i == 0 )
		{
			m_Button[i].ChangeButtonImgState( true, IMAGE_GUILDMAKE_MAKEBUTTON, true );
			m_Button[i].ChangeButtonInfo( 0, 0, 108, 29 );
		}
		else
		{
			m_Button[i].ChangeButtonImgState( true, IMAGE_GUILDMAKE_NEXTBUTTON, true );
			m_Button[i].ChangeButtonInfo( 0, 0, 64, 29 );
		}
	}

	// Exit Button
	m_BtnExit.ChangeButtonImgState( true, IMAGE_GUILDMAKE_BTN_EXIT, false );
	m_BtnExit.ChangeButtonInfo( m_Pos.x+13, m_Pos.y+392, 36, 29 );		
	m_BtnExit.ChangeToolTipText( GlobalText[1002], true );
	
	Show(false);

	return true;
}

void CNewUIGuildMakeWindow::Release()
{
	SAFE_DELETE_ARRAY(m_Button);
	SAFE_DELETE(m_EditBox);

	if(m_pNewUIMng)
	{
		m_pNewUIMng->RemoveUIObj(this);
		m_pNewUIMng = NULL;
	}

	UnloadImages();
}

void CNewUIGuildMakeWindow::LoadImages()
{
	LoadBitmap("Interface\\newui_msgbox_back.jpg", IMAGE_GUILDMAKE_BACK, GL_LINEAR);
	LoadBitmap("Interface\\newui_btn_empty.tga", IMAGE_GUILDMAKE_MAKEBUTTON, GL_LINEAR);
	LoadBitmap("Interface\\newui_btn_empty_small.tga", IMAGE_GUILDMAKE_NEXTBUTTON, GL_LINEAR);
	LoadBitmap("Interface\\newui_item_back01.tga", IMAGE_GUILDMAKE_BACK_TOP, GL_LINEAR);
	LoadBitmap("Interface\\newui_item_back02-L.tga", IMAGE_GUILDMAKE_BACK_LEFT, GL_LINEAR);
	LoadBitmap("Interface\\newui_item_back02-R.tga", IMAGE_GUILDMAKE_BACK_RIGHT, GL_LINEAR);
	LoadBitmap("Interface\\newui_item_back03.tga", IMAGE_GUILDMAKE_BACK_BOTTOM, GL_LINEAR);
	LoadBitmap("Interface\\newui_exit_00.tga", IMAGE_GUILDMAKE_BTN_EXIT, GL_LINEAR);	
	LoadBitmap("Interface\\newui_guildmakeeditbox.tga", IMAGE_GUILDMAKE_EDITBOX, GL_LINEAR);
}

void CNewUIGuildMakeWindow::UnloadImages()
{
	DeleteBitmap(IMAGE_GUILDMAKE_EDITBOX);
	DeleteBitmap(IMAGE_GUILDMAKE_BTN_EXIT);
	DeleteBitmap(IMAGE_GUILDMAKE_NEXTBUTTON);
	DeleteBitmap(IMAGE_GUILDMAKE_MAKEBUTTON);
	DeleteBitmap(IMAGE_GUILDMAKE_BACK_BOTTOM);
	DeleteBitmap(IMAGE_GUILDMAKE_BACK_RIGHT);
	DeleteBitmap(IMAGE_GUILDMAKE_BACK_LEFT);
	DeleteBitmap(IMAGE_GUILDMAKE_BACK_TOP);
	DeleteBitmap(IMAGE_GUILDMAKE_BACK);
}

float CNewUIGuildMakeWindow::GetLayerDepth()
{
	return 4.3f;
}

void CNewUIGuildMakeWindow::ClosingProcess()
{
	selection = {};
	editor = MarkEditor();
	ChangeWindowState(GUILDMAKE_INFO);
	ChangeEditBox(UISTATE_HIDE);

	SendRequestGuildMaster( FALSE );
}

void CNewUIGuildMakeWindow::ChangeWindowState(const GUILDMAKE_STATE state)
{
	m_GuildMakeState = state;
}

void CNewUIGuildMakeWindow::ChangeEditBox(const UISTATES type)
{
	m_EditBox->SetState(type);

	if( type == UISTATE_NORMAL )
	{
		m_EditBox->GiveFocus();
	}

	m_EditBox->SetText(NULL);
}

bool CNewUIGuildMakeWindow::UpdateGMInfo()
{
	m_Button[GUILDMAKEBUTTON_INFO_MAKE].SetPos( m_Pos.x+((190/2)-(108/2)), m_Pos.y+100 );
	m_Button[GUILDMAKEBUTTON_INFO_MAKE].ChangeText(GlobalText[1303]);

	if( m_Button[GUILDMAKEBUTTON_INFO_MAKE].UpdateMouseEvent() )
	{
		SendRequestGuildMaster( TRUE );
		ChangeWindowState(GUILDMAKE_MARK);
		ChangeEditBox(UISTATE_NORMAL);
		if (UseGuildPng() && !IsGuildMark()) SelectMarkColor = 6;
		return true;
	}

	if(m_BtnExit.UpdateMouseEvent() == true)
	{
		g_pNewUISystem->Hide(SEASON3B::INTERFACE_NPCGUILDMASTER);
		return true;
	}

	return false;
}

bool CNewUIGuildMakeWindow::UpdateGMMark()
{
	if (UseGuildPng() && UpdateMarkTools(m_Pos.x, m_Pos.y, gwinhandle->GethWnd()))
		return true;
	m_EditBox->DoAction();

		UpdateEditGuildMark( m_Pos.x, m_Pos.y );

	//button
	m_Button[GUILDMAKEBUTTON_MARK_LNEXT].SetPos(m_Pos.x+15, m_Pos.y+379);
	m_Button[GUILDMAKEBUTTON_MARK_LNEXT].ChangeText(UseGuildPng() ? "Voltar" : GlobalText[1306]);

	m_Button[GUILDMAKEBUTTON_MARK_RNEXT].SetPos(m_Pos.x+110, m_Pos.y+379);
	m_Button[GUILDMAKEBUTTON_MARK_RNEXT].ChangeText(UseGuildPng() ? "Continuar" : GlobalText[1305]);

	if( m_Button[GUILDMAKEBUTTON_MARK_LNEXT].UpdateMouseEvent() )
	{
		ChangeWindowState(GUILDMAKE_INFO);
		ChangeEditBox(UISTATE_HIDE);
		return true;
	}

	if( m_Button[GUILDMAKEBUTTON_MARK_RNEXT].UpdateMouseEvent() )
	{
		char tempText[MAX_PATH] = { 0, };
		wchar_t szReceivedChat[MAX_PATH] = { 0, };

		m_EditBox->GetText(tempText);
		m_EditBox->GetText(szReceivedChat);

		if(CheckSpecialText(szReceivedChat) == true)
		{
			SEASON3B::CreateOkMessageBox(GlobalText[391]);
		}
		else if( IsGuildName( tempText ) == FALSE)
		{
			CreateOkMessageBox(GlobalText[390]);
		}
		else if(IsGuildMark() == FALSE)
		{
			CreateOkMessageBox(GlobalText[426]);
		}
		else
		{
			strcpy( GuildMark[MARK_EDIT].GuildName, tempText );
			ChangeWindowState(GUILDMAKE_RESULTINFO);
			ChangeEditBox(UISTATE_HIDE);

			return true;
		}
	}

	return false;
}

bool CNewUIGuildMakeWindow::UpdateGMResultInfo()
{
	m_Button[GUILDMAKEBUTTON_RESULTINFO_LNEXT].SetPos(m_Pos.x+15, m_Pos.y+379);
	m_Button[GUILDMAKEBUTTON_RESULTINFO_LNEXT].ChangeText(GlobalText[1306]);

	m_Button[GUILDMAKEBUTTON_RESULTINFO_RNEXT].SetPos(m_Pos.x+110, m_Pos.y+379);
	m_Button[GUILDMAKEBUTTON_RESULTINFO_RNEXT].ChangeText(GlobalText[1305]);

	if( m_Button[GUILDMAKEBUTTON_RESULTINFO_LNEXT].UpdateMouseEvent() )
	{
		ChangeWindowState(GUILDMAKE_MARK);
		ChangeEditBox(UISTATE_NORMAL);
		if (UseGuildPng() && !IsGuildMark()) SelectMarkColor = 6;
		return true;
	}

	if( m_Button[GUILDMAKEBUTTON_RESULTINFO_RNEXT].UpdateMouseEvent() )
	{
		BYTE Mark[32];
		for( int i=0 ; i<64; i++ )
		{
			if( i % 2 == 0 )
      			Mark[i / 2] = GuildMark[MARK_EDIT].Mark[i] << 4;
			else
     			Mark[i / 2] += GuildMark[MARK_EDIT].Mark[i];
		}

		SendRequestCreateGuild( 0, GuildMark[MARK_EDIT].GuildName, Mark );
		g_pNewUISystem->Hide(SEASON3B::INTERFACE_NPCGUILDMASTER);
		return true;
	}

	return false;
}

void CNewUIGuildMakeWindow::RenderGMInfo()
{
	char Text[100];

	memset(&Text, 0, sizeof(char)*100);
	sprintf( Text, GlobalText[181]);
	RenderText( Text, m_Pos.x, m_Pos.y+50, 190, 0, 0xFFFFFFFF, 0x00000000, RT3_SORT_CENTER );

	m_Button[GUILDMAKEBUTTON_INFO_MAKE].Render();

	m_BtnExit.Render();
}

void CNewUIGuildMakeWindow::RenderGMMark()
{
	//edit box
	char Text[100];
	memset(&Text, 0, sizeof(char)*100);
	sprintf( Text, GlobalText[182]);
	RenderText( Text, m_Pos.x+10, m_Pos.y+66, 190, 0, 0xFF49B0FF, 0x00000000, RT3_SORT_LEFT );

	RenderImage(IMAGE_GUILDMAKE_EDITBOX, m_Pos.x+45, m_Pos.y+60, 108.f, 23.f);
	m_EditBox->Render();

	RenderGoldRect( m_Pos.x+45, m_Pos.y+95, 130.f, 130.f );
	CreateGuildMark( MARK_EDIT );
	RenderEditGuildMark( m_Pos.x, m_Pos.y );
	if (UseGuildPng()) RenderMarkTools(m_Pos.x, m_Pos.y);

	m_Button[GUILDMAKEBUTTON_MARK_LNEXT].Render();
	m_Button[GUILDMAKEBUTTON_MARK_RNEXT].Render();
}

void CNewUIGuildMakeWindow::RenderGMResultInfo()
{
	const float markSize = 48.f;
	const float frameSize = 54.f;
	const float frameX = m_Pos.x + (190.f - frameSize) * 0.5f;
	const float frameY = m_Pos.y + 70.f;
	const float inset = (frameSize - markSize) * 0.5f;

	CreateGuildMark(MARK_EDIT);
	glColor4f(1.f, 1.f, 1.f, 1.f);
	RenderBitmap(BITMAP_GUILD, frameX + inset, frameY + inset, markSize, markSize);
	RenderGoldRect(frameX, frameY, frameSize, frameSize);

	char Text[100];
	memset(&Text, 0, sizeof(char)*100);
	sprintf( Text, "%s : %s", GlobalText[182], GuildMark[MARK_EDIT].GuildName );
	RenderText( Text, m_Pos.x, m_Pos.y+140, 190, 0, 0xFF49B0FF, 0x00000000, RT3_SORT_CENTER );

	m_Button[GUILDMAKEBUTTON_RESULTINFO_LNEXT].Render();
	m_Button[GUILDMAKEBUTTON_RESULTINFO_RNEXT].Render();
}

void CNewUIGuildMakeWindow::RenderFrame()
{
	if (gmProtect->checkold_school())
	{
		RenderInventoryInterface(m_Pos.x, m_Pos.y, 0);
	}
	else
	{
		RenderImage(IMAGE_GUILDMAKE_BACK, m_Pos.x, m_Pos.y, 190.f, 429.f);
		RenderImage(IMAGE_GUILDMAKE_BACK_TOP, m_Pos.x, m_Pos.y, 190.f, 64.f);
		RenderImage(IMAGE_GUILDMAKE_BACK_LEFT, m_Pos.x, m_Pos.y + 64, 21.f, 320.f);
		RenderImage(IMAGE_GUILDMAKE_BACK_RIGHT, m_Pos.x + 190 - 21, m_Pos.y + 64, 21.f, 320.f);
		RenderImage(IMAGE_GUILDMAKE_BACK_BOTTOM, m_Pos.x, m_Pos.y + 429 - 45, 190.f, 45.f);
	}
	char Text[100];
	memset(&Text, 0, sizeof(char)*100);
	sprintf( Text, GlobalText[180]);
	RenderText( Text, m_Pos.x, m_Pos.y+15, 190, 0, 0xFF49B0FF, 0x00000000, RT3_SORT_CENTER );
}

bool CNewUIGuildMakeWindow::UpdateKeyEvent()
{
	if(g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_NPCGUILDMASTER) == true)
	{
		if(SEASON3B::IsPress(VK_ESCAPE) == true)
		{
			g_pNewUISystem->Hide(SEASON3B::INTERFACE_NPCGUILDMASTER);
			PlayBuffer(SOUND_CLICK01);
			return false;
		}
	}

	return true;
}

bool CNewUIGuildMakeWindow::Update()
{
	return true;
}

bool CNewUIGuildMakeWindow::UpdateMouseEvent()
{
	if(g_pNewUISystem->IsVisible(SEASON3B::INTERFACE_NPCGUILDMASTER) == false)
	{
		return true;
	}

	POINT ptExitBtn1 = { m_Pos.x+169, m_Pos.y+7 };

	if(SEASON3B::IsPress(VK_LBUTTON) && CheckMouseIn(ptExitBtn1.x, ptExitBtn1.y, 13, 12))
	{
		g_pNewUISystem->Hide(SEASON3B::INTERFACE_NPCGUILDMASTER);
		return false;
	}

	bool bResult = false;

	switch( m_GuildMakeState )
	{
	case GUILDMAKE_INFO: bResult = UpdateGMInfo(); 
		break;
	case GUILDMAKE_MARK: bResult = UpdateGMMark(); 
		break;
	case GUILDMAKE_RESULTINFO: bResult = UpdateGMResultInfo(); 
		break;
	}

	if(bResult == true)
	{
		return false;
	}
	
	if(CheckMouseIn(m_Pos.x, m_Pos.y, GUILDMAKE_WIDTH, GUILDMAKE_HEIGHT))
	{
		if(SEASON3B::IsPress(VK_RBUTTON))
		{
			MouseRButton = false;
			MouseRButtonPop = false;
			MouseRButtonPush = false;
		}

		return false;
	}

	return true;
}

bool CNewUIGuildMakeWindow::Render()
{
	EnableAlphaTest();
	glColor4f(1.f, 1.f, 1.f, 1.f);

	RenderFrame();

	switch( m_GuildMakeState )
	{
	case GUILDMAKE_INFO:
		RenderGMInfo(); break;
	case GUILDMAKE_MARK:
		RenderGMMark(); break;
	case GUILDMAKE_RESULTINFO:
		RenderGMResultInfo(); break;
	}

	DisableAlphaBlend();

	return true;
}
