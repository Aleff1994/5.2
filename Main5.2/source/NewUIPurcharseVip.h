#pragma once
#include "NewUIBase.h"
#include "NewUIManager.h"
#include "supportingfeature.h"

namespace SEASON3B
{
	class CNewUIPurcharseVip : public CNewUIObj
	{
		enum IMAGE_LIST
		{
			IMAGE_TOP_BACK3 = BITMAP_IMAGE_FRAME_EMU + 3,
			IMAGE_MEMBERSHIP_DATA = BITMAP_IMAGE_FRAME_EMU + 7,
			IMAGE_button_arrow_l,
			IMAGE_button_arrow_r,
		};
	private:
		CNewUIManager* m_pNewUIMng;
		POINT m_Pos;
		size_t targetIndex;
		size_t m_Duration;
		size_t m_PlanPage = 0;
		std::vector<int> m_Durations;
		std::vector<int> m_Plans;
		struct PlanRates { int zen; int reset; int chaos10; };
		PlanRates m_PlanRates[4] = {};
		std::vector<TEMPLATE_MEMBERSHIP> shopList;
	public:
		CNewUIPurcharseVip();
		virtual~CNewUIPurcharseVip();
		bool Create(CNewUIManager* pNewUIMng, float x, float y);
		void Release();
		void SetPos(float x, float y);
		void SetInfo();
		void LoadImages();
		void UnloadImages();
		bool UpdateKeyEvent();
		bool UpdateMouseEvent();
		bool Render();
		bool Update();
		float GetLayerDepth(); //. 10.5f
		void OpenningProcess();
		void ClosingProcess();


	private:
		size_t FindOffer(size_t column) const;
		bool CanPurchase(size_t index) const;
	};
}
