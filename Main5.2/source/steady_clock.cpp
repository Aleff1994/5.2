#include "stdafx.h"
#include "ClientFrameRate.h"
#include "WorldVisualClock.h"
#include "SkillManager.h"
#include "ZzzOpenglUtil.h"
#include "steady_clock.h"
#include "FrameCostProfile.h"
#include "../../Utilities/AnimationFrameStep.h"
#include "wsclientinline.h"
#include "Time/Timer.h"
#include "MapManager.h"
#include <algorithm>
#include <cstdio>

namespace
{
	int framePacingLimit = 60;

	bool IsAnotherGameClient(DWORD processId)
	{
		static DWORD lastProcess = 0;
		static bool lastResult = false;
		if (processId == lastProcess)
			return lastResult;

		lastProcess = processId;
		lastResult = false;
		HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
		if (!process)
			return false;

		wchar_t currentPath[MAX_PATH] = {};
		wchar_t otherPath[MAX_PATH] = {};
		DWORD otherLength = MAX_PATH;
		const DWORD currentLength = GetModuleFileNameW(nullptr, currentPath, MAX_PATH);
		if (currentLength && currentLength < MAX_PATH &&
			QueryFullProcessImageNameW(process, 0, otherPath, &otherLength))
			lastResult = _wcsicmp(currentPath, otherPath) == 0;
		CloseHandle(process);
		return lastResult;
	}

	int ChooseFramePacingLimit(int foregroundLimit)
	{
		static const int backgroundLimit = GetPrivateProfileIntA(
			"Renderer", "BackgroundFrameLimit", 0, ".\\config.ini");
		static const int otherClientLimit = GetPrivateProfileIntA(
			"Renderer", "OtherClientFrameLimit", 25, ".\\config.ini");

		if (backgroundLimit <= 0 && otherClientLimit <= 0)
			return foregroundLimit;

		const HWND foregroundWindow = GetForegroundWindow();
		DWORD foregroundProcess = 0;
		if (!foregroundWindow || !GetWindowThreadProcessId(foregroundWindow, &foregroundProcess) ||
			foregroundProcess == GetCurrentProcessId())
			return foregroundLimit;

		int limit = foregroundLimit;
		if (backgroundLimit > 0)
			limit = (std::min)(limit, (std::max)(15, backgroundLimit));
		if (otherClientLimit > 0 && IsAnotherGameClient(foregroundProcess))
			limit = (std::min)(limit, (std::max)(15, otherClientLimit));
		return limit;
	}

	HANDLE GetHighResolutionFrameTimer()
	{
		typedef HANDLE(WINAPI* CreateWaitableTimerExWProc)(
			LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);

		static HANDLE timer = []() -> HANDLE
		{
			HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
			if (kernel32 == NULL)
				return NULL;

			CreateWaitableTimerExWProc createTimer =
				reinterpret_cast<CreateWaitableTimerExWProc>(
					GetProcAddress(kernel32, "CreateWaitableTimerExW"));
			if (createTimer == NULL)
				return NULL;

			// CREATE_WAITABLE_TIMER_HIGH_RESOLUTION is available on Windows 10
			// version 1803 and later.  Resolve it dynamically so older systems
			// keep using the existing sleep-plus-short-spin fallback.
			return createTimer(NULL, NULL, 0x00000002,
				TIMER_MODIFY_STATE | SYNCHRONIZE);
		}();

		return timer;
	}

	bool WaitForFrameTimer(const std::chrono::steady_clock::time_point deadline)
	{
		HANDLE timer = GetHighResolutionFrameTimer();
		if (timer == NULL)
			return false;

		const std::chrono::steady_clock::time_point now =
			std::chrono::steady_clock::now();
		if (now >= deadline)
			return true;

		const LONGLONG nanoseconds =
			std::chrono::duration_cast<std::chrono::nanoseconds>(deadline - now).count();
		LARGE_INTEGER dueTime;
		dueTime.QuadPart = -((nanoseconds / 100) > 0 ? (nanoseconds / 100) : 1);

		if (!SetWaitableTimer(timer, &dueTime, 0, NULL, NULL, FALSE))
			return false;

		return WaitForSingleObject(timer, 50) == WAIT_OBJECT_0;
	}

	void RecordFrameDuration(double frameMs, int targetFps)
	{
		static const bool detailedStats = GetPrivateProfileIntA("Renderer", "Stats", 0, ".\\config.ini") != 0;
		static const bool enabled = detailedStats ||
			GetPrivateProfileIntA("Renderer", "FramePacingLog", 0, ".\\config.ini") != 0;
		if (!enabled)
			return;

		static double durations[1200];
		static unsigned count = 0;
		static unsigned overBudget = 0;
		static double elapsedMs = 0.0;
		static bool wasInGame = false;
		static int previousTarget = 0;
		static int previousWorld = -1;
		if (SceneFlag != MAIN_SCENE || !wasInGame || targetFps != previousTarget || World != previousWorld)
		{
			wasInGame = SceneFlag == MAIN_SCENE;
			previousTarget = targetFps;
			previousWorld = World;
			count = overBudget = 0;
			elapsedMs = 0.0;
			return;
		}
		if (frameMs <= 0.0 || targetFps <= 0)
			return;

		if (detailedStats)
			FrameCostProfile::RecordGap(GetTickCount(), GetCurrentProcessId(), World, frameMs, 1000.0 / targetFps);
		durations[count++] = frameMs;
		elapsedMs += frameMs;
		if (frameMs > 2000.0 / targetFps)
			++overBudget;
		if (elapsedMs < 5000.0 && count < sizeof(durations) / sizeof(durations[0]))
			return;

		std::sort(durations, durations + count);
		FILE* log = std::fopen("FramePacing.log", "a");
		if (log)
		{
			std::fprintf(log, "Time=%lu PID=%lu World=%d Frames=%u FPS=%.2f Target=%d P50ms=%.2f P95ms=%.2f P99ms=%.2f MaxMs=%.2f OverDoubleBudget=%u\n",
				GetTickCount(), GetCurrentProcessId(), World, count, 1000.0 * count / elapsedMs, targetFps,
				durations[(count * 50 + 99) / 100 - 1], durations[(count * 95 + 99) / 100 - 1],
				durations[(count * 99 + 99) / 100 - 1], durations[count - 1], overBudget);
			std::fclose(log);
		}
		count = overBudget = 0;
		elapsedMs = 0.0;
	}
}

csteady_clock::csteady_clock()
{
	ping_reg_id = 0;
	counterframe = 0;
	deltaAccumulated = 0.0;
	fpsNormalizer = REFERENCE_FPS;

	speedNormalizer = 1.0;
	normal_check = true;

	frame_limit = 1.f;
	mainthread = std::chrono::high_resolution_clock::now();
	last_check_time = std::chrono::steady_clock::now();

	threadTime = new CTimer();

}

csteady_clock::~csteady_clock()
{
	SAFE_DELETE(threadTime);
}

bool csteady_clock::CheckNormalizer()
{
	return normal_check;
}

double csteady_clock::GetNormalizerFps()
{
	return speedNormalizer;
}

double csteady_clock::GetDeltAccumulated()
{
	return deltaAccumulated;
}

int csteady_clock::GetLimitFps()
{
	return (std::max)(25, (std::min)(240, static_cast<int>(gmProtect->ajust_fps_render)));
}

int csteady_clock::Getframe_per_second()
{
	return 1000 / this->GetLimitFps();
}

void csteady_clock::normalizefps()
{
	if (this->GetLimitFps() == (int)REFERENCE_FPS)
	{
		normal_check = true;
		return;
	}

	const auto currentTime = std::chrono::steady_clock::now();
	const auto period = std::chrono::milliseconds(40);
	const auto elapsed = currentTime - last_check_time;
	normal_check = elapsed >= period;
	if (normal_check)
	{
		// Keep the fractional interval at 60 FPS, without replaying missed ticks after stalls.
		last_check_time = currentTime - elapsed % period;
	}
}

void csteady_clock::LoadInformationFps()
{
	static bool timeinit = false;

	if (!timeinit)
	{
		timeinit = true;
		counterframe = 0;
		frame_limit = 1.0;
		FPS = this->GetLimitFps();
		mainthread = std::chrono::high_resolution_clock::now();
		save_time = threadTime->GetTimeElapsed();
	}

	WorldTime = WorldVisualTimeMs();

	auto current_time = threadTime->GetTimeElapsed();
	double difTime = (current_time - save_time);
	RecordFrameDuration(difTime, framePacingLimit);

	// Keep animation, movement and emission probabilities on one bounded step.
	// A slow frame is never repaid as a burst on the following frame.
	DeltaT = AnimationFrameStep::Seconds(difTime, GetLimitFps(), REFERENCE_FPS);
	fpsNormalizer = 1.0 / DeltaT;
	speedNormalizer = AnimationFrameStep::Scale(DeltaT, REFERENCE_FPS);
	save_time = current_time;
	counterframe++;

	bool finishwating = frame_limit.hasElapsed();
	//
	if (finishwating)
	{
		FPS = counterframe > this->GetLimitFps() ? this->GetLimitFps() : counterframe;
		counterframe = 0;
	}

	if (SceneFlag == MAIN_SCENE)
	{
		if (finishwating)
		{
			runtime_send_ping();
		}
		static ClientFrameRate::SkillElapsed skillTime;
		const int elapsedMs = skillTime.Consume(difTime);
		if (elapsedMs > 0) gSkillManager.CalcSkillDelay(elapsedMs);
	}

	deltaAccumulated += speedNormalizer;

	normalizefps();
}

std::chrono::steady_clock::time_point csteady_clock::GetthreadTime()
{
	// Capture the start of the frame being rendered. The old implementation
	// returned the previous frame start, so thread_sleep alternated between a
	// full wait and almost no wait instead of pacing every frame uniformly.
	const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

	framePacingLimit = ChooseFramePacingLimit(GetLimitFps());

	// Track how long the "outside" portion of the previous frame took (message
	// pump, network I/O, everything that runs before we get back here). If it's
	// small and sane, fold it into a smoothed average so thread_sleep can shave
	// that much off the next sleep instead of oversleeping to compensate.
	if (frameTimingInitialized)
	{
		const double targetFrameTime = 1.0 / static_cast<double>(framePacingLimit);
		const double measuredOutsideTime = std::chrono::duration<double>(now - lastFrameEnd).count();
		FrameCostProfile::Timing().afterWaitMs = measuredOutsideTime * 1000.0;

		if (measuredOutsideTime >= 0.0 && measuredOutsideTime < (targetFrameTime * 0.5))
		{
			outsideFrameTime = (outsideFrameTime * 0.75) + (measuredOutsideTime * 0.25);
		}
		else
		{
			outsideFrameTime = 0.0;
		}
	}

	mainthread = now;
	return mainthread;
}

uintmax_t csteady_clock::thread_sleep(const std::chrono::steady_clock::time_point thread_tick)
{
	using Clock = std::chrono::steady_clock;
	static Clock::time_point nextFrameStart;
	static int previousLimit = 0;
	static int previousScene = -1;
	static int previousWorld = -1;

	const int limit = framePacingLimit;
	const auto interval = std::chrono::duration_cast<Clock::duration>(
		std::chrono::duration<double>(1.0 / limit));
	const auto outside = std::chrono::duration_cast<Clock::duration>(
		std::chrono::duration<double>(outsideFrameTime));
	const auto phaseTolerance = std::chrono::microseconds(750);

	// Carry small wake-up errors into the schedule. Rebase after stalls,
	// loading and FPS changes so the client never tries to catch up a backlog.
	if (previousLimit != limit || previousScene != SceneFlag || previousWorld != World ||
		thread_tick > nextFrameStart + phaseTolerance || thread_tick < nextFrameStart - phaseTolerance)
		nextFrameStart = thread_tick;

	previousLimit = limit;
	previousScene = SceneFlag;
	previousWorld = World;
	nextFrameStart += interval;
	const auto deadline = nextFrameStart - outside;
	auto current_time = Clock::now();
	const auto waitStart = current_time;
	double frame_time = std::chrono::duration<double>(current_time - thread_tick).count();

	if (current_time < deadline)
	{
        // Park for most of the frame. Use a short final guard against timer jitter.
        const auto wake = deadline - std::chrono::microseconds(limit >= 120 ? 240 : 160);
        if (current_time < wake && !WaitForFrameTimer(wake))
        {
            const auto fallback = deadline - std::chrono::milliseconds(1);
            if (Clock::now() < fallback) std::this_thread::sleep_until(fallback);
        }
        while (Clock::now() < deadline) YieldProcessor();
		current_time = std::chrono::steady_clock::now();
		frame_time = std::chrono::duration<double>(current_time - thread_tick).count();
	}

	auto& timing = FrameCostProfile::Timing();
	timing.preWaitMs = timing.workEnd >= thread_tick
		? std::chrono::duration<double, std::milli>(waitStart - timing.workEnd).count() : 0.0;
	timing.waitMs = std::chrono::duration<double, std::milli>(current_time - waitStart).count();
	timing.wakeLateMs = waitStart < deadline
		? (std::max)(0.0, std::chrono::duration<double, std::milli>(current_time - deadline).count()) : 0.0;

	mainthread = current_time;
	lastFrameEnd = current_time;
	timing.waitEnd = current_time;
	frameTimingInitialized = true;

	return static_cast<uintmax_t>(frame_time * 1000);
}

bool csteady_clock::rand_calc_check(int fr)
{
	static std::random_device rd;  // a seed source for the random number engine
	static std::mt19937 gen(rd()); // mersenne_twister_engine seeded with rd()
	static std::uniform_real_distribution<> distrib(0.0, 1.0);

	const auto rand_value = distrib(gen);
	const auto chance = (fr == 1) ? speedNormalizer : (1.0 / fr) * speedNormalizer;

	return rand_value <= chance;
}

void csteady_clock::runtime_send_ping()
{
	int ping_id = ping_reg_id++;

	SendPing(ping_id);

	pingMap[ping_id] = std::chrono::high_resolution_clock::now();
}

void csteady_clock::runtime_recv_ping(int ping_id)
{
	if (pingMap.find(ping_id) != pingMap.end())
	{
		auto endTime = std::chrono::high_resolution_clock::now();
		auto startTime = pingMap[ping_id];
		pingMap.erase(ping_id);
		ping_time = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count();
	}
}

int csteady_clock::get_ping_time()
{
	return ping_time;
}

csteady_clock* csteady_clock::Instance()
{
	static csteady_clock sInstance;
	return &sInstance;
}

DWORD standlimit(DWORD x)
{
	if (gsteady_clock->GetLimitFps() == (int)REFERENCE_FPS)
		return x;

	return (gsteady_clock->GetLimitFps() / REFERENCE_FPS * x);
}

double timepow(double x)
{
	if (gsteady_clock->GetLimitFps() == (int)REFERENCE_FPS)
		return x;

	//return pow(x, gsteady_clock->GetNormalizerFps());
	return pow(x, DeltaT * REFERENCE_FPS);
}

double timefac(double x)
{
	if (gsteady_clock->GetLimitFps() == (int)REFERENCE_FPS)
		return x;

	//return (x * gsteady_clock->GetNormalizerFps());
	return (x * DeltaT * REFERENCE_FPS);
}

double timeNormalizer(double x)
{
	if (gsteady_clock->GetLimitFps() == (int)REFERENCE_FPS)
		return x;

	return (x * gsteady_clock->GetNormalizerFps());
}

bool steady_clock_::numeral(int element) const
{
	if (_runvalueback >= _runvalue)
		return (_runvalueback >= element && _runvalue <= element);
	else
		return (_runvalue >= element && _runvalueback <= element);
}

bool steady_clock_::duration(int element)
{
	if (_runvalueback >= _runvalue)
	{
		return _runvalue <= (std::floor((_runvalueback / element)) * element);
	}
	else
	{
		return _runvalue >= (std::ceil((_runvalueback / element)) * element);
	}
}

bool steady_clock_::residual_duration(int element, int time)
{
	int multiplo;
	double residual_memory1, residual_memory2;

	if (_runvalueback >= _runvalue)
	{
		multiplo = (std::floor((_runvalueback / element)) * element);

		residual_memory1 = (_runvalue - multiplo);
		residual_memory2 = (_runvalueback - multiplo);

		return (residual_memory2 >= time && residual_memory1 <= time);
	}
	else
	{
		multiplo = (std::floor((_runvalue / element)) * element);

		residual_memory1 = (_runvalue - multiplo);
		residual_memory2 = (_runvalueback - multiplo);

		return (residual_memory2 <= time && residual_memory1 >= time);
	}
}

int steady_clock_::factor_res(int time)
{
	int rounded_back = 0;
	int rounded_value = 0;

	if (_runvalueback >= _runvalue)
	{
		rounded_back = static_cast<int>(std::floor(_runvalueback));
		rounded_value = static_cast<int>(std::ceil(_runvalue));
	}
	else
	{
		rounded_back = static_cast<int>(std::ceil(_runvalueback));
		rounded_value = static_cast<int>(std::floor(_runvalue));
	}

	if (rounded_back == rounded_value)
	{
		return (rounded_value % time);
	}
	return -1;
}

float ClientFrameRate::DetailRate(float actual)
{
    return DetailRate(actual, framePacingLimit);
}
