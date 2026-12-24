// Stand-alone tests for src/CycleLogic.h. No game, server API DLL or Windows needed.
//   ASA: cl /std:c++20 /EHsc /I extern\AsaApi\AsaApi\Core\Public /I src tests\logic_tests.cpp && logic_tests.exe configs\config.json --shipped
//   ASE: cl /std:c++20 /EHsc /I extern\AseApi\version\Core\Public /I src tests\logic_tests.cpp && logic_tests.exe configs\config.json --shipped
// The optional argument is a config.json to validate; --shipped also checks the shipped values.

#include <fstream>
#include <iostream>
#include <string>

#include <json.hpp>

#include "CycleLogic.h"

using namespace DayCycleCalibrator;

static int g_failures = 0, g_checks = 0;
#define CHECK(c) do { ++g_checks; if (!(c)) { ++g_failures; std::cerr << "FAILED line " << __LINE__ << ": " #c "\n"; } } while (false)

static bool Near(double a, double b, double by) { return std::abs(a - b) <= by; }

static bool Rejects(const char* text)
{
	try { ParseSettings(nlohmann::json::parse(text)); } catch (const std::exception&) { return true; }
	return false;
}

// Runs a clock with the given speeds (in-game seconds per real second).
struct Sim
{
	Daylight daylight;
	double day, night, clock = 0.0, now = 0.0;

	void Run(ClockProfile& profile, double real)
	{
		for (const double end = now + real; now < end; now += 1.0)
		{
			profile.Observe(now, clock);
			clock += daylight.Contains(clock) ? day : night;
			if (clock >= kDay)
				clock -= kDay;
		}
	}
};

static void Config()
{
	const Settings s = ParseSettings(nlohmann::json::parse(R"({"DaylightHours":0.5,"NightHours":0.25,"DaylightStart":"06:00"})"));
	CHECK(s.daylight_hours == 0.5 && s.night_hours == 0.25);
	CHECK(s.daylight_start == 21600.0 && !s.daylight_end);
	CHECK(ParseSettings(nlohmann::json::parse("{}")).daylight_hours == 4.0);
	CHECK(Rejects("[]"));
	CHECK(Rejects(R"({"NightHours":0})"));
	CHECK(Rejects(R"({"DaylightHours":"four"})"));
	CHECK(Rejects(R"({"DaylightStart":"6:00"})"));
	CHECK(Rejects(R"({"DaylightEnd":"24:00"})"));
	CHECK(Rejects(R"({"DaylightStart":"20:00","DaylightEnd":"06:00"})"));

	CHECK(ChooseDaylight(Settings{}, 18900.0, 73440.0).end == 73440.0);
	CHECK(ChooseDaylight(Settings{}, std::nullopt, std::nullopt).start == 18900.0);
	CHECK(ChooseDaylight(Settings{}, 5.0, 2.0).start == 18900.0);            // nonsense from the game
	CHECK(ChooseDaylight(s, 18900.0, 73440.0).start == 21600.0);             // the config wins
	CHECK(ChooseDaylight(s, 3600.0, 7200.0).start == 3600.0);                // unless it can't fit
}

static void Measuring()
{
	const Daylight daylight;
	{
		ClockProfile profile; // the speeds measured on a live ASA server
		Sim sim{daylight, 3.7612, 4.857, 57600.0};
		CHECK(!profile.Measure(daylight));
		sim.Run(profile, 3600);
		CHECK(!profile.Measure(daylight)); // daylight only
		sim.Run(profile, 3600);
		auto cycle = profile.Measure(daylight);
		CHECK(cycle && cycle->coverage < 0.5);
		CHECK(cycle && Near(cycle->daylight_hours, 4.03, 0.01) && Near(cycle->night_hours, 1.82, 0.01));

		sim.clock = 72000.0;               // SetTimeOfDay, forward and back
		sim.Run(profile, 600);
		sim.clock = 50000.0;
		sim.Run(profile, 22000);
		cycle = profile.Measure(daylight);
		CHECK(cycle && cycle->coverage > 0.99);
		CHECK(cycle && Near(cycle->daylight_hours, 4.028, 0.005) && Near(cycle->night_hours, 1.822, 0.005));

		profile.Clear();
		CHECK(!profile.Measure(daylight));
	}
	{
		ClockProfile profile; // the default cycle, about an hour long
		Sim sim{daylight, 28.0, 28.0};
		sim.Run(profile, 3200);
		const auto cycle = profile.Measure(daylight);
		CHECK(cycle && cycle->coverage > 0.99);
		CHECK(cycle && Near(cycle->daylight_hours + cycle->night_hours, kDay / 28.0 / 3600.0, 0.01));
	}
	{
		ClockProfile profile; // applying the suggested settings must give the wanted lengths
		Sim sim{daylight, 1.554, 4.4};
		sim.Run(profile, 50000);
		const auto before = profile.Measure(daylight);
		CHECK(before.has_value());
		sim.day *= before->daylight_hours / 4.0;
		sim.night *= before->night_hours / 2.0;
		profile.Clear();
		sim.Run(profile, 22000);
		const auto after = profile.Measure(daylight);
		CHECK(after && Near(after->daylight_hours, 4.0, 0.01) && Near(after->night_hours, 2.0, 0.01));
	}
}

static void Reports()
{
	const Daylight daylight;
	const std::vector<std::string> expected{"00:00", "04:26", "08:20", "12:07", "15:54", "19:42"};
	CHECK(SyncTimes(4, 2, daylight) == expected);
	CHECK(SyncTimes(4, 1.5, daylight).empty());
	CHECK(SyncTimes(4, 3, daylight).empty());
	CHECK(SyncTimes(16, 8, daylight).size() == 24);
	CHECK(SyncTimes(30, 18, daylight).empty());

	ClockProfile profile;
	CHECK(Report(profile, daylight, {}, {}).find("needs to see") != std::string::npos);
	Sim sim{daylight, 3.7612, 4.857};
	sim.Run(profile, 22000);
	const std::string text = Report(profile, daylight, {0.371267f, 0.800004f, 0.866650f}, {});
	CHECK(text.find("provisional") == std::string::npos);
	CHECK(text.find("daylight (05:15 to 20:24) 4.03 h, night 1.82 h") != std::string::npos);
	CHECK(text.find("DayTimeSpeedScale=0.805") != std::string::npos);
	CHECK(text.find("NightTimeSpeedScale=0.789") != std::string::npos);
	CHECK(text.find("00:00 04:26 08:20 12:07 15:54 19:42") != std::string::npos);
}

int main(int argc, char** argv)
{
	Config(); Measuring(); Reports();
	if (argc > 1)
	{
		std::ifstream file(argv[1]);
		const Settings s = ParseSettings(nlohmann::json::parse(file, nullptr, true, true));
		if (argc > 2 && std::string(argv[2]) == "--shipped")
			CHECK(s.daylight_hours == 4.0 && s.night_hours == 2.0 && !s.daylight_start && !s.daylight_end);
	}
	std::cout << g_checks - g_failures << "/" << g_checks << " checks passed\n";
	return g_failures == 0 ? 0 : 1;
}
