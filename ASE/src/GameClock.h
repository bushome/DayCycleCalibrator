// GameClock.h - reads the in-game clock. ARK: Survival Evolved side (ArkServerApi / AseApi).

#pragma once

#include <bit> // ArkServerApi's UE.h uses std::bit_cast without including <bit>

#include "API/ARK/Ark.h"
#include "Logger/Logger.h"
#include "Tools.h"

#include <optional>

#include "CycleLogic.h"

namespace Server = ArkApi;

namespace GameClock
{
	struct Reading
	{
		double now = 0.0;   // server world time, seconds
		double clock = 0.0; // in-game seconds since midnight
		DayCycleCalibrator::SpeedScales scales;
		std::optional<double> daylight_start;
		std::optional<double> daylight_end;
	};

	// A float member of the day cycle manager, which the API headers don't describe. Nothing if this
	// server build doesn't have it.
	inline std::optional<double> ReadFloat(const ADayCycleManager* cycle, NativeFieldOffset& field)
	{
		intptr_t offset = 0;
		if (cycle == nullptr || !field.TryGet(offset))
			return std::nullopt;
		return *reinterpret_cast<const float*>(reinterpret_cast<const char*>(cycle) + offset);
	}

	// Nothing while the world is still loading.
	inline std::optional<Reading> Read()
	{
		static NativeFieldOffset current_time{"ADayCycleManager.CurrentTime"};
		static NativeFieldOffset day_start{"ADayCycleManager.DayTimeStart"};
		static NativeFieldOffset day_end{"ADayCycleManager.DayTimeEnd"};

		UWorld* world = Server::GetApiUtils().GetWorld();
		if (world == nullptr)
			return std::nullopt;
		auto* state = static_cast<AShooterGameState*>(world->GameStateField());
		if (state == nullptr)
			return std::nullopt;
		const ADayCycleManager* cycle = UPrimalGlobals::GetDayCycleManager(world);
		if (cycle == nullptr)
			return std::nullopt;

		Reading reading;
		reading.now = static_cast<double>(world->TimeSecondsField());
		reading.clock = ReadFloat(cycle, current_time).value_or(state->DayTimeField());
		reading.scales = {state->DayCycleSpeedScaleField(), state->DayTimeSpeedScaleField(), state->NightTimeSpeedScaleField()};
		reading.daylight_start = ReadFloat(cycle, day_start);
		reading.daylight_end = ReadFloat(cycle, day_end);
		return reading;
	}
}
