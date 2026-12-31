#pragma once
#include "NewUIQuestProgress.h"

#define MAX_INVASION		50

typedef struct
{
	int MonsterIndex;
	int Monster_Kill;
	int MonsterCount;
} INVASION_MONSTER_INFO;

struct INVASION_MAP_ZONE
{
	BYTE map, x, y;
	WORD total, alive;
	bool bossAlive;
};

typedef struct
{
	int index;
	std::string Name;
	DWORD TimeRemaing;
	std::vector<INVASION_MONSTER_INFO> total_monster;
	std::vector<INVASION_MAP_ZONE> zones;
}INVASION_GLOBAL_INFO;

typedef std::map<int, INVASION_GLOBAL_INFO> type_map_invasion;

namespace SEASON3B
{
	class CGMInvasionManager
	{
		enum IMAGE_LIST
		{
			IMAGE_ND_BTN_L = CNewUIQuestProgress::IMAGE_QP_BTN_L,
			IMAGE_ND_BTN_R = CNewUIQuestProgress::IMAGE_QP_BTN_R,
		};
	public:
		CGMInvasionManager();
		virtual~CGMInvasionManager();

		void SetInvasion(int Index, DWORD TimeRemaing, char* Name);
		void SetMonsterKill(int Index, int MonsterIndex, int Monster_Kill, int MonsterCount);
		void SetMonsterCount(int Index, int MonsterIndex, int Monster_Kill, int MonsterCount);
		void SetPos(float RenderFrameX, float RenderFrameY);
		void SetMapZones(int index, std::vector<INVASION_MAP_ZONE>& zones);

		void Update();
		bool UpdateMouseEvent();
		void RenderFrame(float RenderFrameX, float RenderFrameY);
		bool RenderAgendaMap(float left, float top);
		bool RenderAgendaPortrait(float x, float y, float width, float height);
		bool RenderAgendaBoss(int monsterIndex, const char* name, float x, float y, float width, float height);
		void RenderBossHover(const INVASION_MONSTER_INFO* boss, float anchorY);

		void NextInvasion();
		void PreviousInvasion();

		INVASION_GLOBAL_INFO* FindInvasion(int Index);
	private:
		int m_CountActive;
		bool is_Opentable;
		POINT m_Pos;
		float m_RenderFrameX;
		float m_RenderFrameY;
		int currentInvasion;
		std::chrono::steady_clock::time_point last_time;
		type_map_invasion InvasionInfo;
		CHARACTER* m_BossPreview;
		int m_BossPreviewIndex;
		float m_BossPreviewRenderScale;
		float m_BossPreviewCenterY;
		float m_BossPreviewCenterZ;
		float m_BossPreviewMeasuredSize;

		DWORD m_LastAgendaPreview = 0;
		size_t m_SelectedZone = 0;
		int m_MapLoaded = -1;
		bool m_MapAvailable = false;
		bool HandleMapClick(float left, float top, const INVASION_GLOBAL_INFO& invasion);
		void RenderMapPanel(float left, float top, const INVASION_GLOBAL_INFO& invasion);
		void ClearBossPreview();
		bool EnsureBossPreview(int monsterIndex);
		void RenderBossPreview3D(float x, float y, float width, float height);
		//INVASION_GLOBAL_INFO [MAX_INVASION];
	public:
		static CGMInvasionManager* Instance() {
			static CGMInvasionManager sInstance;
			return &sInstance;
		};
	};
}

#define GMInvasionManager			(SEASON3B::CGMInvasionManager::Instance())
