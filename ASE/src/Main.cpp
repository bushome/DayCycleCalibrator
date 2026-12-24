// DayCycleCalibrator - measures how long a map's day and night really last on this server, and works
// out the speed settings that give the lengths you want.
//
// It reads the in-game clock once a second and never changes anything. Everything runs on the game
// thread (the one-second timer and the commands), so the state needs no locking. The game side lives
// in GameClock.h; this file is the same for ASA and ASE.

#include "GameClock.h"

#include <json.hpp>

#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "CycleLogic.h"
#include "PluginGuards.h"

#ifndef PROJECT_NAME
#define PROJECT_NAME "DayCycleCalibrator"
#endif

namespace
{
	using namespace DayCycleCalibrator;

	struct PluginState
	{
		Settings settings;
		SpeedScales scales;
		ClockProfile profile;
		std::vector<PluginGuards::Registration> registrations; // removed first
	};

	std::unique_ptr<PluginState> g_state; // built in Plugin_Init, reset in Plugin_Unload

	Settings LoadSettings()
	{
		const std::string path = Server::Tools::GetCurrentDir() + "/ArkApi/Plugins/" PROJECT_NAME "/config.json";
		std::ifstream file(path);
		if (!file.is_open())
			throw std::runtime_error("cannot open " + path);
		return ParseSettings(nlohmann::json::parse(file, nullptr, true, true)); // comments allowed
	}

	void OnTimer()
	{
		if (!g_state)
			return;
		const std::optional<GameClock::Reading> reading = GameClock::Read();
		if (!reading)
			return;
		if (reading->scales != g_state->scales) // earlier measurements no longer apply
		{
			g_state->scales = reading->scales;
			g_state->profile.Clear();
		}
		g_state->profile.Observe(reading->now, reading->clock);
	}

	std::string Calibrate()
	{
		if (!g_state)
			return "DayCycleCalibrator: not running";
		const std::optional<GameClock::Reading> reading = GameClock::Read();
		if (!reading)
			return "DayCycleCalibrator: the world isn't ready yet";
		const std::string report = Report(g_state->profile,
			ChooseDaylight(g_state->settings, reading->daylight_start, reading->daylight_end),
			reading->scales, g_state->settings);
		Log::GetLog()->info("{}", report);
		return report;
	}

	std::string Reload()
	{
		if (!g_state)
			return "DayCycleCalibrator: not running";
		try
		{
			g_state->settings = LoadSettings();
			Log::GetLog()->info("Config loaded");
			return "DayCycleCalibrator: config reloaded";
		}
		catch (const std::exception& error)
		{
			Log::GetLog()->error("Config reload failed, old settings kept: {}", error.what());
			return std::string("DayCycleCalibrator: reload failed, old settings kept - ") + error.what();
		}
	}

	template <std::string (*Run)()>
	void ConsoleHandler(APlayerController* controller, FString* /*command*/, bool /*write_to_log*/)
	{
		auto* player = static_cast<AShooterPlayerController*>(controller);
		if (player == nullptr || !player->bIsAdmin()())
			return;
		const std::wstring reply = Server::Tools::Utf8Decode(Run());
		Server::GetApiUtils().SendServerMessage(player, FColorList::Green, L"{}", reply.c_str());
	}

	template <std::string (*Run)()>
	void RconHandler(RCONClientConnection* connection, RCONPacket* packet, UWorld* /*world*/)
	{
		FString reply(Run().c_str());
		connection->SendMessageW(packet->Id, 0, &reply);
	}
} // namespace

extern "C" __declspec(dllexport) void Plugin_Init()
{
	Log::Get().Init(PROJECT_NAME);

	auto state = std::make_unique<PluginState>();
	try
	{
		state->settings = LoadSettings();
	}
	catch (const std::exception& error)
	{
		Log::GetLog()->error("Config not loaded, using the built-in defaults: {}", error.what());
	}

	auto& registrations = state->registrations;
	registrations.push_back(PluginGuards::ConsoleCommand("DayCycleCalibrator.Calibrate", &ConsoleHandler<&Calibrate>));
	registrations.push_back(PluginGuards::RconCommand("DayCycleCalibrator.Calibrate", &RconHandler<&Calibrate>));
	registrations.push_back(PluginGuards::ConsoleCommand("DayCycleCalibrator.Reload", &ConsoleHandler<&Reload>));
	registrations.push_back(PluginGuards::RconCommand("DayCycleCalibrator.Reload", &RconHandler<&Reload>));
	registrations.push_back(PluginGuards::TimerCallback("DayCycleCalibrator.Timer", &OnTimer));

	g_state = std::move(state);
}

extern "C" __declspec(dllexport) void Plugin_Unload()
{
	g_state.reset();
}
