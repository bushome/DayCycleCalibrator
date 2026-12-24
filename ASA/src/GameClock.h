// GameClock.h - reads the in-game clock. ARK: Survival Ascended side (AsaApi).

#pragma once

#include "API/ARK/Ark.h"

#include <optional>

#include "CycleLogic.h"

namespace Server = AsaApi;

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

	// Nothing while the world is still loading.
	inline std::optional<Reading> Read()
	{
		if (Server::GetApiUtils().GetStatus() != Server::ServerStatus::Ready)
			return std::nullopt;
		UWorld* world = Server::GetApiUtils().GetWorld();
		if (world == nullptr)
			return std::nullopt;
		auto* state = static_cast<AShooterGameState*>(world->GameStateField().Get());
		ADayCycleManager* cycle = UPrimalGlobals::GetDayCycleManager(world);
		if (state == nullptr || cycle == nullptr)
			return std::nullopt;

		Reading reading;
		reading.now = static_cast<double>(world->TimeSecondsField());
		reading.clock = cycle->CurrentTimeField();
		reading.scales = {state->DayCycleSpeedScaleField(), state->DayTimeSpeedScaleField(), state->NightTimeSpeedScaleField()};
		reading.daylight_start = cycle->DayTimeStartField();
		reading.daylight_end = cycle->DayTimeEndField();
		return reading;
	}
}
