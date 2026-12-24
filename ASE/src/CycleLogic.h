// CycleLogic.h - the game-free half of DayCycleCalibrator: config parsing, clock measurement and the
// calibration report. No game, server API or Windows headers, so tests/logic_tests.cpp can run it
// anywhere. The same file is used in ASA/src and ASE/src.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace DayCycleCalibrator
{
	inline constexpr double kDay = 86400.0; // seconds in an in-game day

	// When daylight starts and ends, in seconds since midnight.
	struct Daylight
	{
		double start = 18900.0; // 05:15
		double end = 73440.0;   // 20:24

		[[nodiscard]] bool Valid() const { return start >= 0.0 && start < end && end <= kDay; }
		[[nodiscard]] bool Contains(double seconds) const { return seconds >= start && seconds < end; }
		[[nodiscard]] double Length() const { return end - start; }
	};

	struct SpeedScales
	{
		float cycle = 1.0f;
		float day = 1.0f;
		float night = 1.0f;

		bool operator==(const SpeedScales&) const = default;
	};

	// ---------------------------------------------------------------------------------------------
	// Config
	// ---------------------------------------------------------------------------------------------

	struct Settings
	{
		double daylight_hours = 4.0; // wanted real hours
		double night_hours = 2.0;
		std::optional<double> daylight_start; // empty: use the game's own value
		std::optional<double> daylight_end;
	};

	inline std::string TimeText(double seconds)
	{
		const int minutes = static_cast<int>(std::lround(seconds / 60.0)) % 1440;
		char text[16];
		std::snprintf(text, sizeof text, "%02d:%02d", minutes / 60, minutes % 60);
		return text;
	}

	// "05:15" -> seconds since midnight; nothing if it isn't a time of day.
	inline std::optional<double> ParseTime(const std::string& text)
	{
		const auto digit = [&](size_t at) { return text[at] >= '0' && text[at] <= '9'; };
		if (text.size() != 5 || text[2] != ':' || !digit(0) || !digit(1) || !digit(3) || !digit(4))
			return std::nullopt;
		const int hours = (text[0] - '0') * 10 + text[1] - '0';
		const int minutes = (text[3] - '0') * 10 + text[4] - '0';
		if (hours > 23 || minutes > 59)
			return std::nullopt;
		return hours * 3600.0 + minutes * 60.0;
	}

	// Json is nlohmann::json; a template so this header doesn't pick which copy is included.
	template <class Json>
	Settings ParseSettings(const Json& root)
	{
		if (!root.is_object())
			throw std::runtime_error("the top level must be an object");
		Settings s;
		s.daylight_hours = root.value("DaylightHours", s.daylight_hours);
		s.night_hours = root.value("NightHours", s.night_hours);
		if (!(s.daylight_hours > 0.0) || !(s.night_hours > 0.0))
			throw std::runtime_error("DaylightHours and NightHours must be above 0");

		const auto time = [&](const char* name) -> std::optional<double>
		{
			const std::string text = root.value(name, std::string("auto"));
			if (text == "auto")
				return std::nullopt;
			const std::optional<double> parsed = ParseTime(text);
			if (!parsed)
				throw std::runtime_error(std::string(name) + " must be \"auto\" or a time like \"05:15\"");
			return parsed;
		};
		s.daylight_start = time("DaylightStart");
		s.daylight_end = time("DaylightEnd");
		if (s.daylight_start && s.daylight_end && *s.daylight_start >= *s.daylight_end)
			throw std::runtime_error("DaylightStart must be earlier than DaylightEnd");
		return s;
	}

	// The config's times win over the game's; anything unusable falls back to the defaults.
	inline Daylight ChooseDaylight(const Settings& settings, std::optional<double> game_start, std::optional<double> game_end)
	{
		Daylight daylight;
		if (game_start && game_end && Daylight{*game_start, *game_end}.Valid())
			daylight = {*game_start, *game_end};
		Daylight wanted = daylight;
		if (settings.daylight_start)
			wanted.start = *settings.daylight_start;
		if (settings.daylight_end)
			wanted.end = *settings.daylight_end;
		return wanted.Valid() ? wanted : daylight;
	}

	// ---------------------------------------------------------------------------------------------
	// Measurement
	// ---------------------------------------------------------------------------------------------

	struct CycleLength
	{
		double daylight_hours = 0.0; // real hours
		double night_hours = 0.0;
		double coverage = 0.0;       // share of the in-game day that was measured, 0 to 1
	};

	// Records how fast the clock runs in three-minute slices of the in-game day. Not every map
	// changes speed at sunrise and sunset, so one rate for each half wouldn't be exact enough.
	class ClockProfile
	{
	public:
		static constexpr double kSlice = 180.0;
		static constexpr size_t kSlices = 480;

		void Clear()
		{
			slices_ = {};
			have_last_ = false;
		}

		// now: the server's world time in seconds. clock: in-game seconds since midnight. Call about
		// once a second. Midnight and jumps of the clock (SetTimeOfDay) are left out.
		void Observe(double now, double clock)
		{
			const double real = now - last_now_;
			const double game = clock - last_clock_;
			if (have_last_ && clock >= 0.0 && clock < kDay && real > 0.0 && real < 30.0 && game > 0.0 &&
				game < kMaxSpeed * real)
			{
				Slice& slice = slices_[(std::min)(static_cast<size_t>(last_clock_ / kSlice), kSlices - 1)];
				slice.game += game;
				slice.real += real;
			}
			last_now_ = now;
			last_clock_ = clock;
			have_last_ = clock >= 0.0 && clock < kDay;
		}

		// Slices not seen yet count as the average of their half. Nothing until both halves have data.
		[[nodiscard]] std::optional<CycleLength> Measure(const Daylight& daylight) const
		{
			Slice total[2];
			size_t seen = 0;
			for (size_t i = 0; i < kSlices; ++i)
			{
				Slice& half = total[Half(i, daylight)];
				half.game += slices_[i].game;
				half.real += slices_[i].real;
				if (slices_[i].real > 0.0)
					++seen;
			}
			if (total[0].real <= 0.0 || total[1].real <= 0.0)
				return std::nullopt;

			double hours[2] = {0.0, 0.0};
			for (size_t i = 0; i < kSlices; ++i)
			{
				const int half = Half(i, daylight);
				const Slice& from = slices_[i].real > 0.0 ? slices_[i] : total[half];
				hours[half] += kSlice * from.real / from.game / 3600.0;
			}
			return CycleLength{hours[0], hours[1], static_cast<double>(seen) / kSlices};
		}

	private:
		// In-game seconds per real second. The default cycle is about 30; anything past this is a jump.
		static constexpr double kMaxSpeed = 600.0;

		struct Slice
		{
			double game = 0.0;
			double real = 0.0;
		};

		static int Half(size_t slice, const Daylight& daylight)
		{
			return daylight.Contains((static_cast<double>(slice) + 0.5) * kSlice) ? 0 : 1;
		}

		std::array<Slice, kSlices> slices_{};
		double last_now_ = 0.0;
		double last_clock_ = 0.0;
		bool have_last_ = false;
	};

	// ---------------------------------------------------------------------------------------------
	// Report
	// ---------------------------------------------------------------------------------------------

	// The time of day at each full real hour of the wanted cycle, starting from midnight. Empty when
	// the cycle isn't a whole number of hours that fits evenly into 24: no daily schedule repeats then.
	inline std::vector<std::string> SyncTimes(double daylight_hours, double night_hours, const Daylight& daylight)
	{
		const double cycle = daylight_hours + night_hours;
		const long hours = std::lround(cycle);
		if (hours < 1 || hours > 24 || std::abs(cycle - static_cast<double>(hours)) > 1e-6 || 24 % hours != 0)
			return {};
		const double day_speed = daylight.Length() / (daylight_hours * 3600.0);
		const double night_speed = (kDay - daylight.Length()) / (night_hours * 3600.0);
		const double sunrise = daylight.start / night_speed;
		const double sunset = sunrise + daylight_hours * 3600.0;

		std::vector<std::string> times;
		for (long hour = 0; hour < hours; ++hour)
		{
			const double real = static_cast<double>(hour) * 3600.0;
			if (real < sunrise)
				times.push_back(TimeText(real * night_speed));
			else if (real < sunset)
				times.push_back(TimeText(daylight.start + (real - sunrise) * day_speed));
			else
				times.push_back(TimeText(daylight.end + (real - sunset) * night_speed));
		}
		return times;
	}

	inline std::string Report(const ClockProfile& profile, const Daylight& daylight, const SpeedScales& scales,
		const Settings& settings)
	{
		const std::optional<CycleLength> cycle = profile.Measure(daylight);
		if (!cycle)
			return "DayCycleCalibrator: needs to see some daylight and some night first";

		char line[400];
		std::snprintf(line, sizeof line,
			"DayCycleCalibrator%s: measured %.0f%% of a day; daylight (%s to %s) %.2f h, night %.2f h; wanted %.2f and %.2f. "
			"Set DayTimeSpeedScale=%.6f and NightTimeSpeedScale=%.6f, keep DayCycleSpeedScale=%.6f",
			cycle->coverage < 0.9 ? " (provisional)" : "", cycle->coverage * 100.0,
			TimeText(daylight.start).c_str(), TimeText(daylight.end).c_str(),
			cycle->daylight_hours, cycle->night_hours, settings.daylight_hours, settings.night_hours,
			scales.day * cycle->daylight_hours / settings.daylight_hours,
			scales.night * cycle->night_hours / settings.night_hours, scales.cycle);
		std::string text = line;

		const std::vector<std::string> times = SyncTimes(settings.daylight_hours, settings.night_hours, daylight);
		if (times.size() > 1)
		{
			text += ". Clock at each real hour of the wanted cycle:";
			for (const std::string& time : times)
				text += " " + time;
		}
		return text;
	}
}
