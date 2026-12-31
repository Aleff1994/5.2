#pragma once

// Extra controls used by the Matrix-style LookAndFeel 2 settings window.
namespace Look2Matrix
{
	inline bool Active()
	{
		return gmProtect != NULL && gmProtect->LookAndFeel == 2;
	}

	struct Settings
	{
		bool renderWeapon = true;
		bool ambientLife = true;
		int playerShadow = 2;
		int maxAnisotropy = 16;
		bool monsterShadow = true;
		bool borderless = false;
		bool reduceMemory = false;
		bool autoCtrl = false;
		bool autoPotion = false;
		bool hideLevelReset = false;
		bool hideLevelPoint = false;
		bool hideStatusPoint = false;
		bool hideAttributes = false;
		bool saveDetails = true;
		bool fontKorean = false;
		bool fontChinese = false;
		bool loadingProgress = false;
	};

	inline Settings Load()
	{
		Settings value;
		const auto read = [](const char* key, bool fallback)
		{
			return GetPrivateProfileIntA("MatrixLook2", key, fallback ? 1 : 0, ".\\config.ini") != 0;
		};
		value.renderWeapon = read("RenderWeapon", true);
		value.ambientLife = read("AmbientLife", true);
		value.playerShadow = (std::max)(0, (std::min)(2, (int)GetPrivateProfileIntA("MatrixLook2", "CharacterShadow", 2, ".\\config.ini")));
		value.maxAnisotropy = (std::max)(2, (std::min)(16, (int)GetPrivateProfileIntA("MatrixLook2", "MaxAnisotropy", 16, ".\\config.ini")));
		value.monsterShadow = read("MonsterShadow", true);
		value.borderless = read("Borderless", false);
		value.reduceMemory = read("ReduceMemory", false);
		value.autoCtrl = read("UseAutoCtrl", false);
		value.autoPotion = read("AutoHPPotion", false);
		value.saveDetails = read("SaveState", true);
		value.hideLevelReset = value.saveDetails && read("HideLevelReset", false);
		value.hideLevelPoint = value.saveDetails && read("HideLevelPoint", false);
		value.hideStatusPoint = value.saveDetails && read("HideStatusPoint", false);
		value.hideAttributes = value.saveDetails && read("HideAttributes", false);
		value.fontKorean = read("Korean", GetPrivateProfileIntA("SettingsFont", "font-korean", 0, ".\\config.ini") != 0);
		value.fontChinese = read("Chinese", GetPrivateProfileIntA("SettingsFont", "font-chinase", 0, ".\\config.ini") != 0);
		value.loadingProgress = read("LoadingProgress", false);
		return value;
	}

	inline Settings& Current()
	{
		static Settings value = Load();
		return value;
	}

	inline void Save(const Settings& value)
	{
		Current() = value;
		const auto writeValue = [](const char* key, const char* value)
		{
			char previous[32];
			GetPrivateProfileStringA("MatrixLook2", key, "", previous, sizeof(previous), ".\\config.ini");
			if (strcmp(previous, value) != 0)
				WritePrivateProfileStringA("MatrixLook2", key, value, ".\\config.ini");
		};
		const auto write = [&](const char* key, bool enabled)
		{
			writeValue(key, enabled ? "1" : "0");
		};
		write("RenderWeapon", value.renderWeapon);
		write("AmbientLife", value.ambientLife);
		char number[16];
		sprintf_s(number, "%d", value.playerShadow);
		writeValue("CharacterShadow", number);
		sprintf_s(number, "%d", value.maxAnisotropy);
		writeValue("MaxAnisotropy", number);
		write("MonsterShadow", value.monsterShadow);
		write("Borderless", value.borderless);
		write("ReduceMemory", value.reduceMemory);
		write("UseAutoCtrl", value.autoCtrl);
		write("AutoHPPotion", value.autoPotion);
		write("SaveState", value.saveDetails);
		write("HideLevelReset", value.saveDetails && value.hideLevelReset);
		write("HideLevelPoint", value.saveDetails && value.hideLevelPoint);
		write("HideStatusPoint", value.saveDetails && value.hideStatusPoint);
		write("HideAttributes", value.saveDetails && value.hideAttributes);
		write("Korean", value.fontKorean);
		write("Chinese", value.fontChinese);
		write("LoadingProgress", value.loadingProgress);
	}
}
