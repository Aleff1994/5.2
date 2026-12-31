// NewUI3DRenderMng.cpp: implementation of the CNewUI3DRenderMng class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "NewUI3DRenderMng.h"
#include "NewUIManager.h"
#include "NewUISystem.h"
#include "NewUIOptionWindow.h"
#include "ZzzInventory.h"

using namespace SEASON3B;

namespace
{
	float NeonClampScale(int value)
	{
		if (value < 50) value = 50;
		if (value > 150) value = 150;
		return (float)value / 100.0f;
	}

	void NeonSetup3DScale(float zOrder)
	{
		float scale = 1.0f;
		float pivotX = 320.0f;
		float pivotY = 240.0f;

		if (g_pOption != NULL)
		{
			if (zOrder == ITEMHOTKEYNUMBER_CAMERA_Z_ORDER)
			{
				scale = NeonClampScale(g_pOption->GetScaleHUD());
				pivotX = 320.0f;
				pivotY = 480.0f;
			}
			else if (zOrder == INVENTORY_CAMERA_Z_ORDER ||
					 zOrder == INFORMATION_CAMERA_Z_ORDER ||
					 zOrder == TOOLTIP_CAMERA_Z_ORDER)
			{
				scale = NeonClampScale(g_pOption->GetScaleWindows());
				pivotX = 320.0f;
				pivotY = 240.0f;
			}
		}

		SetNeonUI3DTransform(scale, pivotX, pivotY);
	}
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

SEASON3B::CNewUI3DCamera::CNewUI3DCamera()
{
	m_iCameraIndex = -1;
	m_uiWidth = 1024;
	m_uiHeight = 768;
	m_fZOrder = INVENTORY_CAMERA_Z_ORDER;
}

SEASON3B::CNewUI3DCamera::~CNewUI3DCamera()
{ 
	Release(); 
}

bool SEASON3B::CNewUI3DCamera::Create(int iCameraIndex, UINT uiWidth, UINT uiHeight, float fZOrder)
{
	Release();

	m_iCameraIndex = iCameraIndex;
	m_uiWidth = uiWidth;
	m_uiHeight = uiHeight;
	m_fZOrder = fZOrder;

	return true;
}

void SEASON3B::CNewUI3DCamera::Release()
{
	RemoveAll3DRenderObjs();
	m_deque2DEffects.clear();
}

bool SEASON3B::CNewUI3DCamera::IsEmpty()
{ 
	return m_list3DObjs.empty(); 
}

void SEASON3B::CNewUI3DCamera::Add3DRenderObj(INewUI3DRenderObj* pObj)
{
	if(std::find(m_list3DObjs.begin(), m_list3DObjs.end(), pObj) == m_list3DObjs.end())
	{
		m_list3DObjs.push_back(pObj);
	}
}

void SEASON3B::CNewUI3DCamera::Remove3DRenderObj(INewUI3DRenderObj* pObj)
{
	type_list_3dobj::iterator vi = std::find(m_list3DObjs.begin(), m_list3DObjs.end(), pObj);
	if(vi != m_list3DObjs.end())
	{
		m_list3DObjs.erase(vi);
	}
}

void SEASON3B::CNewUI3DCamera::RemoveAll3DRenderObjs()
{
	m_list3DObjs.clear();
}

void SEASON3B::CNewUI3DCamera::RenderUI2DEffect(UI_2DEFFECT_CALLBACK pCallbackFunc, LPVOID pClass, DWORD dwParamA, DWORD dwParamB)
{
	UI_2DEFFECT_INFO UI2DEffectInfo;
	UI2DEffectInfo.pCallbackFunc = pCallbackFunc;
	UI2DEffectInfo.pClass = pClass;
	UI2DEffectInfo.dwParamA = dwParamA;
	UI2DEffectInfo.dwParamB = dwParamB;

	m_deque2DEffects.push_back(UI2DEffectInfo);
}

void SEASON3B::CNewUI3DCamera::DeleteUI2DEffectObject(UI_2DEFFECT_CALLBACK pCallbackFunc)
{
	type_deque_2deffect::iterator di = m_deque2DEffects.begin();
	for(; di != m_deque2DEffects.end(); di++)
	{
		if((*di).pCallbackFunc == pCallbackFunc)
		{
			m_deque2DEffects.erase(di);
			break;
		}
	}
}

#ifdef SYSTEM_OPTION_RENDER
void SEASON3B::CNewUI3DCamera::resize(int width, int height)
{
	m_uiWidth = width;
	m_uiHeight = height;
}
#endif // SYSTEM_OPTION_RENDER

int SEASON3B::CNewUI3DCamera::GetCameraIndex() const
{ 
	return m_iCameraIndex; 
}

float SEASON3B::CNewUI3DCamera::GetLayerDepth()
{
	//. fZOrder == fLayerDepth
	return m_fZOrder;
}


bool SEASON3B::CNewUI3DCamera::Render()
{
	if(m_list3DObjs.empty())
		return true;

	NeonSetup3DScale(m_fZOrder);

	// SIX PHASE18: do not touch the OpenGL projection/depth state when
	// every 3D UI object is currently invisible.  This preserves all UI
	// behavior while avoiding needless state changes and glClear calls.
	bool hasVisible3DObj = false;
	for (type_list_3dobj::const_iterator vi = m_list3DObjs.begin(); vi != m_list3DObjs.end(); ++vi)
	{
		if (*vi && (*vi)->IsVisible())
		{
			hasVisible3DObj = true;
			break;
		}
	}

	if (m_fZOrder != TOOLTIP_CAMERA_Z_ORDER && hasVisible3DObj)
	{
		EndBitmap();
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadIdentity();
		glViewport2(0, 0, m_uiWidth, m_uiHeight);
		gluPerspective2(1.f, (float)(m_uiWidth) / (float)(m_uiHeight), RENDER_ITEMVIEW_NEAR, RENDER_ITEMVIEW_FAR);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glLoadIdentity();
		const float identityCamera[3][4] = { { 1.f, 0.f, 0.f, 0.f }, { 0.f, 1.f, 0.f, 0.f }, { 0.f, 0.f, 1.f, 0.f } };
		memcpy(CameraMatrix, identityCamera, sizeof(identityCamera));
		EnableDepthTest();
		EnableDepthMask();
		glClear(GL_DEPTH_BUFFER_BIT);

		type_list_3dobj::iterator li = m_list3DObjs.begin();
		for (; li != m_list3DObjs.end(); li++)
		{
			if ((*li)->IsVisible())
			{
				(*li)->Render3D();
			}
		}
		UpdateMousePositionn();

		glMatrixMode(GL_MODELVIEW);
		glPopMatrix();
		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		BeginBitmap();
	}

	while(!m_deque2DEffects.empty())
	{
		UI_2DEFFECT_INFO& UI2DEffectInfo = m_deque2DEffects.front();
		if(UI2DEffectInfo.pCallbackFunc)
		{
			(*UI2DEffectInfo.pCallbackFunc)(UI2DEffectInfo.pClass, UI2DEffectInfo.dwParamA, UI2DEffectInfo.dwParamB);
		}
		m_deque2DEffects.pop_front();
	}

	ResetNeonUI3DTransform();
	return true;
}

bool SEASON3B::CNewUI3DCamera::Update()
{
	//. DOING NOTHING
	return true;
}

bool SEASON3B::CNewUI3DCamera::UpdateMouseEvent()
{
	//. DOING NOTHING
	return true;
}

bool SEASON3B::CNewUI3DCamera::UpdateKeyEvent()
{
	//. DOING NOTHING
	return true;
}

SEASON3B::CNewUI3DRenderMng::CNewUI3DRenderMng() 
{
	m_pNewUIMng = NULL;
}

SEASON3B::CNewUI3DRenderMng::~CNewUI3DRenderMng() 
{ 
	Release(); 
}

bool SEASON3B::CNewUI3DRenderMng::Create(CNewUIManager* pNewUIMng)
{
	m_pNewUIMng = pNewUIMng;
	return true;
}

void SEASON3B::CNewUI3DRenderMng::Release()
{ 
	RemoveAll3DRenderObjs(); 
}

void SEASON3B::CNewUI3DRenderMng::Add3DRenderObj(INewUI3DRenderObj* pObj, float fZOrder)
{
	CNewUI3DCamera* pCamera = FindCamera(fZOrder);
	if(NULL == pCamera)
	{
		int iAvailableCameraIndex = FindAvailableCameraIndex();
		if(-1 != iAvailableCameraIndex)
		{
			pCamera = new CNewUI3DCamera;
			pCamera->Create(iAvailableCameraIndex, WindowWidth, WindowHeight, fZOrder);
			pCamera->Add3DRenderObj(pObj);
			m_pNewUIMng->AddUIObj(iAvailableCameraIndex, pCamera);
			m_listCamera.push_back(pCamera);
		}
		else
		{
#ifdef _DEBUG
			__asm { int 3 };
#endif // _DEBUG
		}
	}
	else
	{
		pCamera->Add3DRenderObj(pObj);
	}	
}
void SEASON3B::CNewUI3DRenderMng::Remove3DRenderObj(INewUI3DRenderObj* pObj)
{
	type_list_camera::iterator li = m_listCamera.begin();
	for(; li != m_listCamera.end(); li++)
	{
		(*li)->Remove3DRenderObj(pObj);
		if((*li)->IsEmpty())
		{
			if (m_pNewUIMng)
				m_pNewUIMng->RemoveUIObj(*li);
			delete (*li);
			li = m_listCamera.erase(li);
			break;
		}
	}
}

void SEASON3B::CNewUI3DRenderMng::RemoveAll3DRenderObjs()
{
	type_list_camera::iterator li = m_listCamera.begin();
	for(; li != m_listCamera.end(); li++)
	{
		if(m_pNewUIMng)
			m_pNewUIMng->RemoveUIObj(*li);
		delete (*li);
	}
	m_listCamera.clear();
}

void SEASON3B::CNewUI3DRenderMng::RenderUI2DEffect(float fZOrder, UI_2DEFFECT_CALLBACK pCallbackFunc, LPVOID pClass, DWORD dwParamA, DWORD dwParamB)
{
	CNewUI3DCamera* pCamera = FindCamera(fZOrder);

	if(pCamera)
		pCamera->RenderUI2DEffect(pCallbackFunc, pClass, dwParamA, dwParamB);
}

void SEASON3B::CNewUI3DRenderMng::DeleteUI2DEffectObject(UI_2DEFFECT_CALLBACK pCallbackFunc)
{
	type_list_camera::iterator li = m_listCamera.begin();
	for(; li != m_listCamera.end(); li++)
		(*li)->DeleteUI2DEffectObject(pCallbackFunc);
}


#ifdef SYSTEM_OPTION_RENDER
void SEASON3B::CNewUI3DRenderMng::Reload3DEffectObject(int width, int height)
{
	type_list_camera::iterator li = m_listCamera.begin();
	for (; li != m_listCamera.end(); li++)
	{
		(*li)->resize(width, height);
	}
}
#endif // SYSTEM_OPTION_RENDER

CNewUI3DCamera* SEASON3B::CNewUI3DRenderMng::FindCamera(float fZOrder)
{
	type_list_camera::iterator li = m_listCamera.begin();
	for (; li != m_listCamera.end(); li++)
	{
		if ((*li)->GetLayerDepth() == fZOrder)
			return (*li);
	}
	return NULL;
}

int SEASON3B::CNewUI3DRenderMng::FindAvailableCameraIndex()
{
	for(int iIndex=INTERFACE_3DRENDERING_CAMERA_BEGIN; iIndex<INTERFACE_3DRENDERING_CAMERA_END; iIndex++)
	{
		type_list_camera::iterator li = m_listCamera.begin();
		for(; li != m_listCamera.end(); li++)
		{
			if((*li)->GetCameraIndex() == iIndex)
				break;
		}
		if(li == m_listCamera.end())
			return iIndex;
	}
	return -1;
}
