#include "plugin.hpp"
#include "ScaleData.hpp"
#include "ScalaParser.hpp"
#include <history.hpp>
#include <osdialog.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <random>
#include <string>
#include <vector>

// Ultra Tropic (Warrior Audio Labs): generative arpeggiator.
// Spec: UltraTropic_Design_Spec.md (owner co-designed 2026-12-12).
// Param/input/output enum order = panel creation (tab) order.

static float utSan(float v) { return std::isfinite(v) ? v : 0.f; }
static int utClampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float utClampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float utClamp01(float v) { return utClampf(utSan(v), 0.f, 1.f); }

static const int kStepsPerQuarter[7] = {1, 2, 3, 4, 6, 8, 12};
static const char* kShapeNames[8] = {"Up", "Down", "Up-Down", "Down-Up", "Random", "Forward", "Backward", "Side to Side"};
static const char* kCharacterNames[8] = {"Neutral", "Psychedelic", "Dub", "Dubstep", "Garage", "Reggae", "Euclidean", "Turing"};
static const float kChordIntervals[9][4] = {
	{0.f, 4.f, 7.f, 0.f}, {0.f, 3.f, 7.f, 0.f}, {0.f, 3.f, 6.f, 0.f}, {0.f, 4.f, 8.f, 0.f},
	{0.f, 4.f, 7.f, 11.f}, {0.f, 3.f, 7.f, 10.f}, {0.f, 4.f, 7.f, 10.f}, {0.f, 2.f, 7.f, 0.f}, {0.f, 5.f, 7.f, 0.f}};
static const int kChordSizes[9] = {3, 3, 3, 3, 4, 4, 4, 3, 3};
static const char* kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char* kScaleNames[28] = {"Chromatic", "Major", "Natural Minor", "Harmonic Minor", "Melodic Minor", "Dorian", "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Whole Tone", "Blues", "Just Major", "Pythagorean", "Quarter-Comma Meantone", "Hijaz", "Rast", "Bayati", "Persian", "Hirajoshi", "Insen", "Pelog", "Slendro", "19-EDO", "24-EDO", "31-EDO", "Bohlen-Pierce", "Colundi", "Custom Scala"};

// Character generation defaults: density, probability, swing, mutation, randomness.
struct CharacterDefaults { float density, probability, swing, mutation, randomness; };
static const CharacterDefaults kCharacterDefaults[8] = {
	{0.75f, 1.00f, 0.00f, 0.35f, 0.20f}, // Neutral
	{0.85f, 0.90f, 0.10f, 0.65f, 0.70f}, // Psychedelic
	{0.55f, 0.85f, 0.25f, 0.30f, 0.30f}, // Dub
	{0.45f, 0.95f, 0.00f, 0.40f, 0.25f}, // Dubstep
	{0.80f, 0.92f, 0.35f, 0.45f, 0.35f}, // Garage
	{0.60f, 0.88f, 0.30f, 0.30f, 0.30f}, // Reggae
	{0.62f, 1.00f, 0.00f, 0.25f, 0.15f}, // Euclidean
	{0.70f, 0.95f, 0.05f, 0.55f, 0.50f}, // Turing
};

static int pingpongIndex(long k, int n) {
	if (n <= 1) return 0;
	long period = 2L * n - 2;
	long p = ((k % period) + period) % period;
	return (int) (p < n ? p : period - p);
}
static int sideIndex(long k, int n) {
	if (n <= 1) return 0;
	long kk = ((k % n) + n) % n;
	long p = kk / 2;
	int low = (int) p;
	int high = n - 1 - (int) p;
	return (kk % 2 == 0) ? low : high;
}
static bool euclidFilled(int stepInBar, int spb, float density) {
	int fills = (int) std::round(utClamp01(density) * (float) spb);
	if (fills <= 0) return false;
	if (fills >= spb) return true;
	return ((stepInBar * fills) % spb) < fills;
}

struct UltraTropic : Module {
	enum ParamId {
		PITCH_SOURCE_PARAM, RUN_PARAM, PANIC_PARAM,
		TEMPO_PARAM, DIVISION_PARAM, LENGTH_PARAM, SWING_PARAM,
		SHAPE_PARAM, CHARACTER_PARAM, DENSITY_PARAM, PROBABILITY_PARAM, RANDOMNESS_PARAM, MUTATION_PARAM,
		PATTERN_SHIFT_PARAM, PATTERN_SHIFT_BARS_PARAM, LOCK_PARAM, REGENERATE_PARAM, RESET_BUTTON_PARAM,
		ROOT_PARAM, SCALE_PARAM, OCTAVE_RANGE_PARAM, OCTAVE_SHIFT_PARAM, CHORD_MODE_PARAM,
		TRANSPOSE_PARAM, TRANSPOSE_UNIT_PARAM, TRANSPOSE_UP_PARAM, TRANSPOSE_DOWN_PARAM, TRANSPOSE_CV_ATTEN_PARAM, CHORD_TYPE_PARAM,
		GATE_LENGTH_PARAM, TIE_PARAM, VELOCITY_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		IN_CLOCK, IN_RUN, IN_RESET, IN_GATE, IN_PITCH, IN_REGENERATE, IN_TEMPO_CV, IN_TRANSPOSE_CV,
		IN_LENGTH_CV, IN_DIVISION_CV, IN_DENSITY_CV, IN_PROBABILITY_CV, IN_RANDOMNESS_CV, IN_SWING_CV, IN_OCTAVE_SHIFT_CV, IN_MUTATION_CV,
		IN_DIRECTION_CV, IN_VELOCITY_CV,
		INPUTS_LEN
	};
	enum OutputId { OUT_PITCH, OUT_GATE, OUT_VELOCITY, OUT_EOC, OUT_CLOCK, OUTPUTS_LEN };
	enum LightId { STEP_LIGHT, LIGHTS_LEN };

	enum EngineMode { ENGINE_STORED = 0, ENGINE_LIVE = 1 };
	int engineMode = ENGINE_STORED;

	// ---- spoken-value quantities ----
	static float parseFirstFloat(const std::string& s, bool* ok) {
		const char* c = s.c_str();
		while (*c && !((*c >= '0' && *c <= '9') || *c == '-' || *c == '+')) c++;
		if (!*c) { if (ok) *ok = false; return 0.f; }
		char* end = nullptr;
		float v = std::strtof(c, &end);
		if (ok) *ok = end != c && std::isfinite(v);
		return v;
	}
	struct EffPercentQuantity : ParamQuantity {
		int cvIn = -1;
		float maxFrac = 1.f;
		float effFrac() {
			auto* m = dynamic_cast<UltraTropic*>(module);
			if (!m) return utClampf(getValue(), 0.f, maxFrac);
			return m->effFrac((int) paramId, cvIn, maxFrac);
		}
		std::string getDisplayValueString() override {
			return string::f("%.0f%%", (double) (effFrac() * 100.f));
		}
		void setDisplayValueString(std::string s) override {
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (ok) setValue(utClampf(v / 100.f, 0.f, maxFrac));
		}
	};
	struct TempoQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<UltraTropic*>(module);
			float bpm = m ? m->effTempoBpm() : getValue();
			return string::f("%.0f BPM", (double) std::round(bpm));
		}
		void setDisplayValueString(std::string s) override {
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (ok) setValue(utClampf(v, 30.f, 300.f));
		}
	};
	struct LengthQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<UltraTropic*>(module);
			int bars = m ? m->effLengthBars() : (int) std::round(getValue());
			return string::f("%d bars", bars);
		}
		void setDisplayValueString(std::string s) override {
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (ok) setValue((float) utClampi((int) std::round(v), 1, 4));
		}
	};
	struct RootQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int idx = utClampi((int) std::round(getValue()), 0, 11);
			return kNoteNames[idx];
		}
		void setDisplayValueString(std::string s) override {
			std::string up = s;
			for (char& c : up) if (c >= 'a' && c <= 'z') c = (char) (c - 32);
			for (int i = 0; i < 12; i++) {
				std::string n = kNoteNames[i];
				if (n.size() == 2 && up.rfind(n, 0) == 0) { setValue((float) i); return; }
			}
			for (int i = 0; i < 12; i++) {
				std::string n = kNoteNames[i];
				if (up.rfind(n, 0) == 0) { setValue((float) i); return; }
			}
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (ok) setValue((float) utClampi((int) std::round(v) - 1, 0, 11));
		}
	};
	struct ScaleQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			int idx = utClampi((int) std::round(getValue()), 0, 27);
			auto* m = dynamic_cast<UltraTropic*>(module);
			if (idx == 27 && m && m->customScale.loaded && !m->customScale.name.empty())
				return m->customScale.name;
			return kScaleNames[idx];
		}
		void setDisplayValueString(std::string s) override {
			std::string low = s;
			for (char& c : low) if (c >= 'A' && c <= 'Z') c = (char) (c + 32);
			for (int i = 0; i < 28; i++) {
				std::string n = kScaleNames[i];
				for (char& c : n) if (c >= 'A' && c <= 'Z') c = (char) (c + 32);
				if (low == n) { setValue((float) i); return; }
			}
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (ok) setValue((float) utClampi((int) std::round(v) - 1, 0, 27));
		}
	};
	struct OctaveRangeQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			return string::f("%d octaves", utClampi((int) std::round(getValue()), 1, 4));
		}
		void setDisplayValueString(std::string s) override {
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (ok) setValue((float) utClampi((int) std::round(v), 1, 4));
		}
	};
	struct OctaveShiftQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<UltraTropic*>(module);
			int eff = m ? m->effOctaveShift() : (int) std::round(getValue());
			return string::f("%+d octaves", eff);
		}
		void setDisplayValueString(std::string s) override {
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (ok) setValue((float) utClampi((int) std::round(v), -3, 3));
		}
	};
	struct TransposeQuantity : ParamQuantity {
		std::string getDisplayValueString() override {
			auto* m = dynamic_cast<UltraTropic*>(module);
			int semi = m ? m->effTransposeSemi() : (int) std::round(getValue());
			if (m && m->params[TRANSPOSE_UNIT_PARAM].getValue() > 0.5f)
				return string::f("%+d octaves", (int) std::round(semi / 12.f));
			return string::f("%+d semitones", semi);
		}
		void setDisplayValueString(std::string s) override {
			bool ok = false;
			float v = parseFirstFloat(s, &ok);
			if (!ok) return;
			auto* m = dynamic_cast<UltraTropic*>(module);
			bool octMode = m && m->params[TRANSPOSE_UNIT_PARAM].getValue() > 0.5f;
			float semis = octMode ? v * 12.f : v;
			setValue(utClampf(semis, -24.f, 24.f));
		}
	};

	UltraTropic() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		configSwitch(PITCH_SOURCE_PARAM, 0.f, 2.f, 0.f, "Pitch source", {"Auto", "Generated", "Input"});
		configSwitch(RUN_PARAM, 0.f, 1.f, 1.f, "Run", {"Stopped", "Running"});
		configButton(PANIC_PARAM, "MIDI Panic");
		configParam<TempoQuantity>(TEMPO_PARAM, 30.f, 300.f, 120.f, "Tempo", " BPM");
		configSwitch(DIVISION_PARAM, 0.f, 6.f, 3.f, "Step division",
			{"Quarter note", "Eighth note", "Eighth triplet", "Sixteenth note", "Sixteenth triplet", "Thirty-second", "Thirty-second triplet"});
		configParam<LengthQuantity>(LENGTH_PARAM, 1.f, 4.f, 1.f, "Pattern length");
		getParamQuantity(LENGTH_PARAM)->snapEnabled = true;
		configParam<EffPercentQuantity>(SWING_PARAM, 0.f, 0.75f, 0.f, "Swing", " %", 0.f, 100.f);
		configSwitch(SHAPE_PARAM, 0.f, 7.f, 0.f, "Direction shape",
			{"Up", "Down", "Up-Down", "Down-Up", "Random", "Forward", "Backward", "Side to Side"});
		configSwitch(CHARACTER_PARAM, 0.f, 7.f, 0.f, "Character",
			{"Neutral", "Psychedelic", "Dub", "Dubstep", "Garage", "Reggae", "Euclidean", "Turing"});
		configParam<EffPercentQuantity>(DENSITY_PARAM, 0.f, 1.f, 0.75f, "Density", " %", 0.f, 100.f);
		configParam<EffPercentQuantity>(PROBABILITY_PARAM, 0.f, 1.f, 1.f, "Probability", " %", 0.f, 100.f);
		configParam<EffPercentQuantity>(RANDOMNESS_PARAM, 0.f, 1.f, 0.20f, "Randomness", " %", 0.f, 100.f);
		configParam<EffPercentQuantity>(MUTATION_PARAM, 0.f, 1.f, 0.35f, "Mutation", " %", 0.f, 100.f);
		configSwitch(PATTERN_SHIFT_PARAM, 0.f, 1.f, 0.f, "Pattern Shift", {"Off", "On"});
		configParam(PATTERN_SHIFT_BARS_PARAM, 1.f, 64.f, 4.f, "Pattern Shift Bars", " bars");
		getParamQuantity(PATTERN_SHIFT_BARS_PARAM)->snapEnabled = true;
		configSwitch(LOCK_PARAM, 0.f, 1.f, 0.f, "Pattern Lock", {"Off", "On"});
		configButton(REGENERATE_PARAM, "Regenerate pattern");
		configButton(RESET_BUTTON_PARAM, "Reset pattern");
		configParam<RootQuantity>(ROOT_PARAM, 0.f, 11.f, 0.f, "Root");
		getParamQuantity(ROOT_PARAM)->snapEnabled = true;
		configParam<ScaleQuantity>(SCALE_PARAM, 0.f, 27.f, 2.f, "Scale");
		getParamQuantity(SCALE_PARAM)->snapEnabled = true;
		configParam<OctaveRangeQuantity>(OCTAVE_RANGE_PARAM, 1.f, 4.f, 2.f, "Octave range");
		getParamQuantity(OCTAVE_RANGE_PARAM)->snapEnabled = true;
		configParam<OctaveShiftQuantity>(OCTAVE_SHIFT_PARAM, -3.f, 3.f, 0.f, "Octave shift");
		getParamQuantity(OCTAVE_SHIFT_PARAM)->snapEnabled = true;
		configSwitch(CHORD_MODE_PARAM, 0.f, 1.f, 0.f, "Chord mode", {"Off", "On"});
		configParam<TransposeQuantity>(TRANSPOSE_PARAM, -24.f, 24.f, 0.f, "Transpose");
		getParamQuantity(TRANSPOSE_PARAM)->snapEnabled = true;
		configSwitch(TRANSPOSE_UNIT_PARAM, 0.f, 1.f, 0.f, "Transpose unit", {"Semitones", "Octaves"});
		configButton(TRANSPOSE_UP_PARAM, "Transpose up");
		configButton(TRANSPOSE_DOWN_PARAM, "Transpose down");
		configParam(TRANSPOSE_CV_ATTEN_PARAM, -1.f, 1.f, 1.f, "Transpose CV amount", " %", -100.f, 100.f);
		configSwitch(CHORD_TYPE_PARAM, 0.f, 8.f, 0.f, "Chord type",
			{"Major", "Minor", "Diminished", "Augmented", "Major 7", "Minor 7", "Dominant 7", "Suspended 2", "Suspended 4"});
		// Gate length and velocity keep percent displays via percent ranges (no CV pairing needed for gate length).
		configParam(GATE_LENGTH_PARAM, 0.01f, 1.f, 0.5f, "Gate length", " %", 0.f, 100.f);
		configSwitch(TIE_PARAM, 0.f, 1.f, 0.f, "Tie legato", {"Off", "On"});
		configParam<EffPercentQuantity>(VELOCITY_PARAM, 0.f, 1.f, 0.8f, "Velocity level", " %", 0.f, 100.f);

		auto setCv = [this](int pid, int cv) {
			if (auto* q = dynamic_cast<EffPercentQuantity*>(getParamQuantity(pid)))
				q->cvIn = cv;
		};
		setCv(SWING_PARAM, IN_SWING_CV);
		dynamic_cast<EffPercentQuantity*>(getParamQuantity(SWING_PARAM))->maxFrac = 0.75f;
		setCv(DENSITY_PARAM, IN_DENSITY_CV);
		setCv(PROBABILITY_PARAM, IN_PROBABILITY_CV);
		setCv(RANDOMNESS_PARAM, IN_RANDOMNESS_CV);
		setCv(MUTATION_PARAM, IN_MUTATION_CV);
		setCv(VELOCITY_PARAM, IN_VELOCITY_CV);

		configInput(IN_CLOCK, "Clock input");
		configInput(IN_RUN, "Run input");
		configInput(IN_RESET, "Reset input");
		configInput(IN_GATE, "Gate input (step)");
		configInput(IN_PITCH, "Pitch input");
		configInput(IN_REGENERATE, "Regenerate trigger");
		configInput(IN_TEMPO_CV, "Tempo CV");
		configInput(IN_TRANSPOSE_CV, "Transpose CV");
		configInput(IN_LENGTH_CV, "Length CV");
		configInput(IN_DIVISION_CV, "Division CV");
		configInput(IN_DENSITY_CV, "Density CV");
		configInput(IN_PROBABILITY_CV, "Probability CV");
		configInput(IN_RANDOMNESS_CV, "Randomness CV");
		configInput(IN_SWING_CV, "Swing CV");
		configInput(IN_OCTAVE_SHIFT_CV, "Octave Shift CV");
		configInput(IN_MUTATION_CV, "Mutation CV");
		configInput(IN_DIRECTION_CV, "Direction CV");
		configInput(IN_VELOCITY_CV, "Velocity CV");

		configOutput(OUT_PITCH, "Pitch output");
		configOutput(OUT_GATE, "Gate output");
		configOutput(OUT_VELOCITY, "Velocity output");
		configOutput(OUT_EOC, "End of pattern output");
		configOutput(OUT_CLOCK, "Clock output");

		rng.seed((unsigned) rack::random::u32() ^ (unsigned) (uintptr_t) this ^ 0x5eed1234u);
		lastCharacter = 0;
		activeLength = 1;
		activeDivision = 3;
	}

	// ---- effective-value helpers ----
	float paramVal(int pid) { return utSan(params[pid].getValue()); }
	int paramInt(int pid, int lo, int hi) { return utClampi((int) std::round(paramVal(pid)), lo, hi); }
	bool connected(int iid) { return inputs[iid].isConnected(); }
	float cvVolts(int iid) { return connected(iid) ? utSan(inputs[iid].getVoltage()) : 0.f; }
	// CV adds a fraction of full scale: 0-10 V -> +maxFrac, clamped.
	float effFrac(int pid, int cvIn, float maxFrac) {
		float v = paramVal(pid);
		if (cvIn >= 0 && connected(cvIn))
			v += utClampf(cvVolts(cvIn), 0.f, 10.f) / 10.f * maxFrac;
		return utClampf(v, 0.f, maxFrac);
	}
	int effQuantized(int pid, int cvIn, int count) {
		if (cvIn >= 0 && connected(cvIn)) {
			float t = utClampf(cvVolts(cvIn), 0.f, 10.f) / 10.f;
			return utClampi((int) std::round(t * (float) (count - 1)), 0, count - 1);
		}
		return utClampi((int) std::round(paramVal(pid)), 0, count - 1);
	}
	int effLengthBars() { return effQuantized(LENGTH_PARAM, IN_LENGTH_CV, 4) + 1; }
	int effDivisionIdx() { return effQuantized(DIVISION_PARAM, IN_DIVISION_CV, 7); }
	int effShapeIdx() { return effQuantized(SHAPE_PARAM, IN_DIRECTION_CV, 8); }
	float effTempoBpm() {
		float bpm = utClampf(paramVal(TEMPO_PARAM), 30.f, 300.f);
		if (connected(IN_TEMPO_CV))
			bpm += utClampf(cvVolts(IN_TEMPO_CV), 0.f, 10.f) * 15.f;
		return utClampf(bpm, 30.f, 300.f);
	}
	int effTransposeSemi() {
		int semi = (int) std::round(paramVal(TRANSPOSE_PARAM));
		if (connected(IN_TRANSPOSE_CV)) {
			float atten = utClampf(paramVal(TRANSPOSE_CV_ATTEN_PARAM), -1.f, 1.f);
			semi += (int) std::round(atten * cvVolts(IN_TRANSPOSE_CV));
		}
		return utClampi(semi, -36, 36);
	}
	int effOctaveShift() {
		int oct = paramInt(OCTAVE_SHIFT_PARAM, -3, 3);
		if (connected(IN_OCTAVE_SHIFT_CV))
			oct += (int) std::round(cvVolts(IN_OCTAVE_SHIFT_CV) / 12.f);
		return utClampi(oct, -4, 4);
	}
	float densityEff() { return effFrac(DENSITY_PARAM, IN_DENSITY_CV, 1.f); }
	float probabilityEff() { return effFrac(PROBABILITY_PARAM, IN_PROBABILITY_CV, 1.f); }
	float randomnessEff() { return effFrac(RANDOMNESS_PARAM, IN_RANDOMNESS_CV, 1.f); }
	float mutationEff() { return effFrac(MUTATION_PARAM, IN_MUTATION_CV, 1.f); }
	float swingEff() { return effFrac(SWING_PARAM, IN_SWING_CV, 0.75f); }
	float velocityLevelEff() { return effFrac(VELOCITY_PARAM, IN_VELOCITY_CV, 1.f); }
	float gateLengthEff() { return utClamp01(paramVal(GATE_LENGTH_PARAM)); }
	float rng01() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng); }
	int stepsPerBar(int divIdx) const {
		static const int spb[7] = {4, 8, 12, 16, 24, 32, 48};
		return spb[utClampi(divIdx, 0, 6)];
	}
	bool isTripletDivision(int divIdx) const { return divIdx == 2 || divIdx == 4 || divIdx == 6; }

	// ---- scales and pools ----
	ScaleData customScale;

	ScaleData effectiveScaleData() {
		int idx = paramInt(SCALE_PARAM, 0, 27);
		if (idx == 27 && customScale.loaded)
			return customScale;
		ScaleData sc;
		buildFactoryScale(idx > 26 ? 0 : idx, sc);
		sc.loaded = true;
		return sc;
	}
	std::vector<float> buildPoolFromScale(float rootVolts, const ScaleData& scIn, int octaves) const {
		std::vector<float> out;
		ScaleData sc = scIn;
		if (sc.degrees.empty()) sc.degrees = {0.f};
		float period = sc.period > 0.f ? sc.period : 1200.f;
		std::vector<float> inner;
		for (float d : sc.degrees)
			if (d < period - 0.01f) inner.push_back(d);
		if (inner.empty()) inner.push_back(0.f);
		if (std::find(inner.begin(), inner.end(), 0.f) == inner.end())
			inner.insert(inner.begin(), 0.f);
		std::sort(inner.begin(), inner.end());
		octaves = utClampi(octaves, 1, 4);
		for (int o = 0; o < octaves; o++)
			for (float d : inner)
				out.push_back(utClampf(rootVolts + (o * period + d) / 1200.f, -10.f, 10.f));
		if (out.empty()) out.push_back(rootVolts);
		return out;
	}
	std::vector<float> generatedPool() {
		float rootVolts = (float) paramInt(ROOT_PARAM, 0, 11) / 12.f;
		return buildPoolFromScale(rootVolts, effectiveScaleData(), paramInt(OCTAVE_RANGE_PARAM, 1, 4));
	}
	// Input pool in volts, lowest first. A single note expands through the scale.
	std::vector<float> inputPoolRaw() {
		std::vector<float> vals;
		if (connected(IN_PITCH)) {
			int ch = inputs[IN_PITCH].getChannels();
			for (int c = 0; c < ch; c++) {
				float v = utSan(inputs[IN_PITCH].getVoltage(c));
				if (std::isfinite(v)) vals.push_back(utClampf(v, -10.f, 10.f));
			}
		} else if (!heldMidi.empty()) {
			for (int n : heldMidi) vals.push_back(((float) n - 60.f) / 12.f);
		}
		std::sort(vals.begin(), vals.end());
		return vals;
	}
	std::vector<float> inputPoolEffective(bool* expandedMono = nullptr, float* monoRoot = nullptr) {
		std::vector<float> raw = inputPoolRaw();
		if (expandedMono) *expandedMono = false;
		if (monoRoot) *monoRoot = 0.f;
		if (raw.size() == 1) {
			if (expandedMono) *expandedMono = true;
			if (monoRoot) *monoRoot = raw[0];
			return buildPoolFromScale(raw[0], effectiveScaleData(), paramInt(OCTAVE_RANGE_PARAM, 1, 4));
		}
		return raw;
	}
	enum SourceMode { SRC_GENERATED = 0, SRC_INPUT = 1 };
	int resolveSource() {
		int sel = paramInt(PITCH_SOURCE_PARAM, 0, 2);
		if (sel == 1) return SRC_GENERATED;
		if (sel == 2) return SRC_INPUT;
		if (connected(IN_PITCH) && inputs[IN_PITCH].getChannels() > 0) return SRC_INPUT;
		if (!heldMidi.empty()) return SRC_INPUT;
		return SRC_GENERATED;
	}
	std::vector<float> currentPool(int source) {
		if (source == SRC_INPUT) {
			std::vector<float> p = inputPoolEffective();
			if (!p.empty()) return p;
		}
		return generatedPool();
	}

	// ---- shape walks ----
	int shapeWalkGen(int shape, long k, int n) {
		if (n <= 1) return 0;
		switch (shape) {
			case 1: return n - 1 - (int) (k % n);
			case 2: return pingpongIndex(k, n);
			case 3: return n - 1 - pingpongIndex(k, n);
			case 4: {
				std::uniform_int_distribution<int> d(0, n - 1);
				return d(rng);
			}
			case 7: return sideIndex(k, n);
			default: return (int) (k % n); // Up, Forward, Backward (generation walk)
		}
	}
	int shapeWalkLive(int shape, long k, int n) {
		if (shape == 5) shape = 0; // Forward aliases Up in Live
		if (shape == 6) shape = 1; // Backward aliases Down in Live
		if (shape == 4) {
			if (n <= 1) return 0;
			std::uniform_int_distribution<int> d(0, n - 1);
			return d(rng);
		}
		return shapeWalkGen(shape, k, n);
	}
	std::deque<int> turingQueue;
	int turingNext(int n, float randomness) {
		if (n <= 1) return 0;
		if (turingQueue.empty()) {
			int sz = stepsPerBar(activeDivision);
			std::uniform_int_distribution<int> d(0, n - 1);
			for (int i = 0; i < sz; i++) turingQueue.push_back(d(rng));
		}
		int idx = utClampi(turingQueue.front(), 0, n - 1);
		turingQueue.pop_front();
		int ni = idx;
		if (rng01() < randomness) {
			std::uniform_int_distribution<int> d(0, n - 1);
			ni = d(rng);
		} else {
			ni = utClampi(idx + (rng01() < 0.5f ? -1 : 1), 0, n - 1);
		}
		turingQueue.push_back(ni);
		return idx;
	}
	float accentVelocity(int character, int stepInBar, int spb) {
		float v = 0.62f;
		if (spb > 0 && stepInBar % 4 == 0) v += 0.20f;
		switch (character) {
			case 1: v += (rng01() - 0.5f) * 0.5f; break;                    // Psychedelic wander
			case 2: if (stepInBar % 2 == 1) v += 0.12f; break;              // Dub offbeats
			case 3: if (stepInBar == 0) v += 0.28f; else if (stepInBar % 8 == 4) v += 0.10f; break; // Dubstep half-time
			case 4: if (stepInBar % 4 == 2) v += 0.18f; break;              // Garage shuffle
			case 5: if (stepInBar % 2 == 1) v += 0.15f; break;              // Reggae bubble
			default: break;
		}
		v += (rng01() - 0.5f) * 0.20f;
		return utClampf(v, 0.05f, 1.f);
	}

	// ---- stored pattern ----
	struct StoredStep {
		int poolIndex = 0;
		float volts = 0.f;
		bool gate = false;
		float velocity = 0.8f;
	};
	std::vector<StoredStep> pattern;
	long genWalkBase = 0;

	void generatePatternFull() {
		int spb = stepsPerBar(activeDivision);
		int total = utClampi(activeLength * spb, 1, 192);
		int source = resolveSource();
		std::vector<float> pool = currentPool(source);
		if (pool.empty()) pool = generatedPool();
		int n = (int) pool.size();
		int character = paramInt(CHARACTER_PARAM, 0, 7);
		float density = densityEff();
		float randomness = randomnessEff();
		int shape = effShapeIdx();

		std::vector<char> filled((size_t) total, 0);
		if (character == 6) { // Euclidean: even spread per bar
			for (int s = 0; s < total; s++)
				filled[(size_t) s] = euclidFilled(s % spb, spb, density) ? 1 : 0;
		} else {
			int count = utClampi((int) std::round(density * (float) total), 0, total);
			std::vector<int> idxs((size_t) total);
			for (int i = 0; i < total; i++) idxs[(size_t) i] = i;
			for (int i = 0; i < count; i++) {
				std::uniform_int_distribution<int> d(i, total - 1);
				int j = d(rng);
				std::swap(idxs[(size_t) i], idxs[(size_t) j]);
				filled[(size_t) idxs[(size_t) i]] = 1;
			}
		}

		pattern.assign((size_t) total, StoredStep());
		turingQueue.clear();
		for (int s = 0; s < total; s++) {
			int idx;
			if (character == 7) idx = turingNext(n, randomness);
			else idx = shapeWalkGen(shape, genWalkBase + s, n);
			if (filled[(size_t) s] && randomness > 0.f && rng01() < randomness && n > 1) {
				std::uniform_int_distribution<int> d(0, n - 1);
				idx = d(rng);
			}
			StoredStep st;
			st.poolIndex = idx;
			st.volts = pool.empty() ? 0.f : pool[(size_t) utClampi(idx, 0, n - 1)];
			st.gate = filled[(size_t) s] != 0;
			st.velocity = accentVelocity(character, s % spb, spb);
			pattern[(size_t) s] = st;
		}
		genWalkBase += total;
		barsSinceShift = 0;
	}
	void mutatePatternRenewal() {
		if (pattern.empty()) { generatePatternFull(); return; }
		int spb = stepsPerBar(activeDivision);
		int total = (int) pattern.size();
		int source = resolveSource();
		std::vector<float> pool = currentPool(source);
		if (pool.empty()) pool = generatedPool();
		int n = (int) pool.size();
		int character = paramInt(CHARACTER_PARAM, 0, 7);
		float density = densityEff();
		float randomness = randomnessEff();
		float mutation = mutationEff();
		int shape = effShapeIdx();
		for (int s = 0; s < total; s++) {
			if (rng01() >= mutation) continue;
			int idx;
			if (character == 7) idx = turingNext(n, randomness);
			else idx = shapeWalkGen(shape, genWalkBase + s, n);
			if (randomness > 0.f && rng01() < randomness && n > 1) {
				std::uniform_int_distribution<int> d(0, n - 1);
				idx = d(rng);
			}
			bool gate = (character == 6) ? euclidFilled(s % spb, spb, density) : (rng01() < density);
			StoredStep st;
			st.poolIndex = idx;
			st.volts = pool.empty() ? 0.f : pool[(size_t) utClampi(idx, 0, n - 1)];
			st.gate = gate;
			st.velocity = accentVelocity(character, s % spb, spb);
			pattern[(size_t) s] = st;
		}
		genWalkBase += total;
	}

	// ---- transport / playback state ----
	std::mt19937 rng;
	bool panicLatched = false;
	bool prevSounded = false;
	bool prevRunning = false;
	bool prevRunHigh = false;
	double phaseSec = 0.0;
	double stepDurNominalSec = 0.125;
	double extIntervalSec = 0.0;
	long extSamplesSinceEdge = 0;
	long samplesSinceAdvance = 0;
	double lastStepDurSec = 0.0;
	int stepInBar = 0;
	int barInPattern = 0;
	int activeLength = 1;
	int activeDivision = 3;
	long liveCounter = 0;
	int barsSinceShift = 0;
	bool resetPending = false;
	float gateTimerSec = 0.f;
	float currentVelVolts = 0.f;
	float currentPitchVolts = 0.f;
	std::vector<float> currentChordVolts;
	int lastCharacter = 0;
	float stepLightB = 0.f;
	dsp::SchmittTrigger panicTrig, regenBtnTrig, resetBtnTrig, transUpTrig, transDownTrig;
	dsp::SchmittTrigger clockTrig, gateTrig, resetInTrig, regenInTrig;
	dsp::PulseGenerator eocPulse, clockPulse;
	std::vector<int> heldMidi;
	int midiChannel = 0; // 0 = Omni, 1-16
	midi::InputQueue midiInput;

	bool isLocked() { return paramVal(LOCK_PARAM) > 0.5f; }
	bool isPatternShiftOn() { return paramVal(PATTERN_SHIFT_PARAM) > 0.5f; }
	int patternShiftBars() { return paramInt(PATTERN_SHIFT_BARS_PARAM, 1, 64); }

	void doPanic() {
		panicLatched = true;
		heldMidi.clear();
		gateTimerSec = 0.f;
		prevSounded = false;
		currentVelVolts = 0.f;
		turingQueue.clear();
	}

	void resetPosition() {
		stepInBar = 0;
		barInPattern = 0;
		liveCounter = 0;
		barsSinceShift = 0;
		prevSounded = false;
		turingQueue.clear();
	}

	int wrapIndex(int idx, int n) const {
		if (n <= 1) return 0;
		int r = idx % n;
		return r < 0 ? r + n : r;
	}

	void applyCharacterDefaults(int character) {
		const CharacterDefaults& d = kCharacterDefaults[utClampi(character, 0, 7)];
		params[DENSITY_PARAM].setValue(d.density);
		params[PROBABILITY_PARAM].setValue(d.probability);
		params[SWING_PARAM].setValue(d.swing);
		params[MUTATION_PARAM].setValue(d.mutation);
		params[RANDOMNESS_PARAM].setValue(d.randomness);
	}

	void reseedLiveState() {
		liveCounter = 0;
		turingQueue.clear();
	}

	// Boundary processing on entering a new bar (stepInBar has just wrapped to 0).
	// Returns true if a full regeneration/reseed just happened.
	bool handleBarBoundary() {
		barsSinceShift++;
		bool regenerated = false;
		int newLen = effLengthBars();
		int newDiv = effDivisionIdx();
		bool structuralChange = (newLen != activeLength || newDiv != activeDivision);
		if (structuralChange && !isLocked()) {
			activeLength = newLen;
			activeDivision = newDiv;
			if (engineMode == ENGINE_STORED) {
				generatePatternFull();
				regenerated = true;
			}
		}
		if (isPatternShiftOn() && !isLocked() && barsSinceShift >= patternShiftBars()) {
			barsSinceShift = 0;
			if (engineMode == ENGINE_STORED) {
				generatePatternFull();
			} else {
				reseedLiveState();
			}
			regenerated = true;
		}
		return regenerated;
	}
	void handleCycleBoundary() {
		eocPulse.trigger(0.01f);
		if (engineMode == ENGINE_STORED && !isLocked())
			mutatePatternRenewal();
	}

	void playCurrentStep(const ProcessArgs& args) {
		(void) args;
		currentChordVolts.clear();
		if (panicLatched) {
			prevSounded = false;
			currentVelVolts = 0.f;
			return;
		}
		int spb = stepsPerBar(activeDivision);
		int character = paramInt(CHARACTER_PARAM, 0, 7);
		int shape = effShapeIdx();
		int source = resolveSource();
		bool chordMode = paramVal(CHORD_MODE_PARAM) > 0.5f;
		float prob = probabilityEff();
		float shiftVolts = (float) effTransposeSemi() / 12.f + (float) effOctaveShift();

		bool sounding = false;
		float basePitch = 0.f;
		float vel01 = 0.f;
		std::vector<float> chordBase;

		if (engineMode == ENGINE_STORED) {
			if (pattern.empty()) generatePatternFull();
			int total = (int) pattern.size();
			if (total <= 0) return;
			int pos = utClampi(barInPattern, 0, activeLength - 1) * spb + stepInBar;
			pos = utClampi(pos, 0, total - 1);
			if (shape == 6) pos = total - 1 - pos; // Backward playback order
			const StoredStep& st = pattern[(size_t) pos];
			sounding = st.gate;
			vel01 = st.velocity;
			if (source == SRC_INPUT) {
				bool expanded = false;
				std::vector<float> pool = inputPoolEffective(&expanded);
				if (pool.empty()) {
					sounding = false;
				} else {
					int wi = wrapIndex(st.poolIndex, (int) pool.size());
					basePitch = pool[(size_t) wi];
					if (chordMode) {
						if (!expanded && pool.size() >= 2) {
							float offset = pool[(size_t) wi] - pool[0];
							for (float v : pool) chordBase.push_back(v + offset);
						}
					}
				}
			} else {
				basePitch = st.volts;
			}
		} else {
			std::vector<float> pool = currentPool(source);
			int n = (int) pool.size();
			if (n > 0) {
				int idx;
				if (character == 7) idx = turingNext(n, randomnessEff());
				else idx = shapeWalkLive(shape, liveCounter, n);
				bool candidate;
				if (character == 6) candidate = euclidFilled(stepInBar, spb, densityEff());
				else candidate = rng01() < densityEff();
				float randEff = randomnessEff();
				if (candidate && randEff > 0.f && rng01() < randEff && n > 1) {
					std::uniform_int_distribution<int> d(0, n - 1);
					idx = d(rng);
				}
				sounding = candidate;
				basePitch = pool[(size_t) utClampi(idx, 0, n - 1)];
				vel01 = accentVelocity(character, stepInBar, spb);
				if (chordMode && source == SRC_INPUT) {
					bool expanded = false;
					std::vector<float> rawPool = inputPoolRaw();
					if (!expanded && (int) rawPool.size() >= 2) {
						float offset = basePitch - rawPool[0];
						// basePitch is from the effective pool; with >=2 raw notes effective==raw.
						for (float v : rawPool) chordBase.push_back(v + offset);
					}
				}
				if (pool.empty()) sounding = false;
			}
			liveCounter++;
		}

		if (sounding && rng01() >= prob) sounding = false;

		if (sounding) {
			// Chord construction
			if (chordMode) {
				if (chordBase.empty()) {
					int ct = paramInt(CHORD_TYPE_PARAM, 0, 8);
					int sz = kChordSizes[ct];
					float rootV = basePitch + shiftVolts;
					for (int i = 0; i < sz; i++)
						currentChordVolts.push_back(utClampf(rootV + kChordIntervals[ct][i] / 12.f, -10.f, 10.f));
				} else {
					for (float v : chordBase)
						currentChordVolts.push_back(utClampf(v + shiftVolts, -10.f, 10.f));
				}
				currentPitchVolts = currentChordVolts.empty() ? basePitch + shiftVolts : currentChordVolts[0];
			} else {
				currentPitchVolts = utClampf(basePitch + shiftVolts, -10.f, 10.f);
				currentChordVolts.clear();
			}
			currentVelVolts = utClampf(vel01, 0.f, 1.f) * velocityLevelEff() * 10.f;
			float dur = stepDurNominalSec;
			bool tied = paramVal(TIE_PARAM) > 0.5f && prevSounded;
			gateTimerSec = (float) (dur * (tied ? 1.0 : (double) gateLengthEff()));
		} else {
			currentVelVolts = 0.f;
			currentChordVolts.clear();
		}
		prevSounded = sounding;
		clockPulse.trigger(0.002f);
		stepLightB = 1.f;
	}

	void advanceStep(const ProcessArgs& args) {
		if (samplesSinceAdvance > 0) {
			lastStepDurSec = (double) samplesSinceAdvance / (double) args.sampleRate;
			samplesSinceAdvance = 0;
		}
		if (resetPending) {
			resetPosition();
			resetPending = false;
		}
		int spb = stepsPerBar(activeDivision);
		stepInBar++;
		bool regenerated = false;
		if (stepInBar >= spb) {
			stepInBar = 0;
			barInPattern++;
			regenerated = handleBarBoundary();
			spb = stepsPerBar(activeDivision);
			if (barInPattern >= activeLength) {
				barInPattern = 0;
				if (!regenerated) handleCycleBoundary();
				else eocPulse.trigger(0.01f);
			}
		}
		playCurrentStep(args);
	}

	double currentStepDurNominal() {
		// Externally driven (clock or gate pulses): the measured interval
		// between advances is one step, whatever the division.
		if ((connected(IN_CLOCK) || connected(IN_GATE)) && lastStepDurSec > 0.002)
			return lastStepDurSec;
		double bpm = (double) effTempoBpm();
		return 60.0 / bpm / (double) kStepsPerQuarter[activeDivision];
	}
	double currentStepDurWithSwing() {
		double dur = currentStepDurNominal();
		if (connected(IN_CLOCK) || isTripletDivision(activeDivision))
			return dur;
		float swing = swingEff();
		if (stepInBar % 2 == 1) dur *= (1.0 + (double) swing);
		else dur *= (1.0 - (double) swing);
		return dur > 0.001 ? dur : 0.001;
	}

	void process(const ProcessArgs& args) override {
		float dt = 1.f / args.sampleRate;
		samplesSinceAdvance++;

		// Character selection loads generation defaults (once per change).
		int character = paramInt(CHARACTER_PARAM, 0, 7);
		if (character != lastCharacter) {
			applyCharacterDefaults(character);
			lastCharacter = character;
		}

		// Buttons (edge-triggered).
		if (panicTrig.process(paramVal(PANIC_PARAM) >= 0.5f)) doPanic();
		if (regenBtnTrig.process(paramVal(REGENERATE_PARAM) >= 0.5f)) {
			if (engineMode == ENGINE_STORED && !isLocked()) generatePatternFull();
		}
		if (transUpTrig.process(paramVal(TRANSPOSE_UP_PARAM) >= 0.5f)) stepTranspose(+1);
		if (transDownTrig.process(paramVal(TRANSPOSE_DOWN_PARAM) >= 0.5f)) stepTranspose(-1);
		if (resetBtnTrig.process(paramVal(RESET_BUTTON_PARAM) >= 0.5f)) requestReset();
		if (regenInTrig.process(connected(IN_REGENERATE) ? inputs[IN_REGENERATE].getVoltage() : 0.f)) {
			if (engineMode == ENGINE_STORED && !isLocked()) generatePatternFull();
		}
		if (resetInTrig.process(connected(IN_RESET) ? inputs[IN_RESET].getVoltage() : 0.f)) requestReset();

		// MIDI input (held notes + CC123 panic).
		processMidi(args.frame);

		bool runHigh = inputs[IN_RUN].isConnected() && inputs[IN_RUN].getVoltage() >= 1.f;
		bool running = (paramVal(RUN_PARAM) > 0.5f || runHigh) && !panicLatched;
		bool anyRun = (paramVal(RUN_PARAM) > 0.5f || runHigh);
		if (running && !prevRunning) {
			playCurrentStep(args);
			phaseSec = 0.0;
		}
		// Panic release: a fresh Run assertion (low-to-high) after the panic.
		if (panicLatched && anyRun && !prevRunHigh) {
			// A fresh Run assertion after panic releases the latch and plays.
			panicLatched = false;
			heldMidi.clear();
			playCurrentStep(args);
			phaseSec = 0.0;
			running = anyRun;
		}
		prevRunHigh = anyRun;
		prevRunning = running;

		stepDurNominalSec = currentStepDurNominal();

		if (running && !panicLatched) {
			extSamplesSinceEdge++;
			bool clockPatched = connected(IN_CLOCK);
			bool gatePatched = connected(IN_GATE);
			if (clockPatched) {
				if (clockTrig.process(inputs[IN_CLOCK].getVoltage())) {
					if (extSamplesSinceEdge > 0)
						extIntervalSec = (double) extSamplesSinceEdge * (double) dt;
					extSamplesSinceEdge = 0;
					advanceStep(args);
				}
			} else if (gatePatched) {
				// Gate pulses are the step source; the internal clock stays silent.
				if (gateTrig.process(inputs[IN_GATE].getVoltage()))
					advanceStep(args);
			} else {
				phaseSec += dt;
				double dur = currentStepDurWithSwing();
				int guard = 0;
				while (phaseSec >= dur && guard++ < 8) {
					phaseSec -= dur;
					advanceStep(args);
					dur = currentStepDurWithSwing();
				}
				if (guard >= 8) phaseSec = 0.0;
			}
		}

		if (gateTimerSec > 0.f) gateTimerSec -= dt;
		stepLightB = stepLightB > dt * 5.f ? stepLightB - dt * 5.f : 0.f;
		lights[STEP_LIGHT].setBrightness(stepLightB);

		// Outputs.
		bool chordActive = !currentChordVolts.empty();
		int outCh = chordActive ? (int) currentChordVolts.size() : 1;
		if (outputs[OUT_PITCH].getChannels() != outCh)
			outputs[OUT_PITCH].setChannels(outCh);
		if (chordActive) {
			for (int c = 0; c < outCh; c++)
				outputs[OUT_PITCH].setVoltage(currentChordVolts[(size_t) c], c);
		} else {
			outputs[OUT_PITCH].setVoltage(currentPitchVolts, 0);
		}
		float gateV = (!panicLatched && gateTimerSec > 0.f) ? 10.f : 0.f;
		outputs[OUT_GATE].setVoltage(gateV);
		outputs[OUT_VELOCITY].setVoltage(panicLatched ? 0.f : currentVelVolts);
		outputs[OUT_EOC].setVoltage(eocPulse.process(dt) ? 10.f : 0.f);
		outputs[OUT_CLOCK].setVoltage(clockPulse.process(dt) ? 10.f : 0.f);
		stepDurNominalSec = currentStepDurNominal();
	}

	void stepTranspose(int dir) {
		bool octMode = paramVal(TRANSPOSE_UNIT_PARAM) > 0.5f;
		int step = octMode ? 12 : 1;
		int v = (int) std::round(paramVal(TRANSPOSE_PARAM)) + dir * step;
		params[TRANSPOSE_PARAM].setValue((float) utClampi(v, -24, 24));
	}
	void requestReset() {
		if (paramVal(RUN_PARAM) > 0.5f || (inputs[IN_RUN].isConnected() && inputs[IN_RUN].getVoltage() >= 1.f)) {
			resetPending = true;
		} else {
			resetPosition();
		}
	}

	void processMidi(int64_t frame) {
		midi::Message msg;
		while (midiInput.tryPop(&msg, frame)) {
			int ch = (int) msg.getChannel() + 1;
			if (midiChannel != 0 && ch != midiChannel) continue;
			uint8_t st = msg.getStatus();
			if (st == 0x9 && msg.getValue() > 0) {
				int note = (int) msg.getNote();
				if (std::find(heldMidi.begin(), heldMidi.end(), note) == heldMidi.end()) {
					heldMidi.push_back(note);
					std::sort(heldMidi.begin(), heldMidi.end());
				}
			} else if (st == 0x8 || (st == 0x9 && msg.getValue() == 0)) {
				int note = (int) msg.getNote();
				heldMidi.erase(std::remove(heldMidi.begin(), heldMidi.end(), note), heldMidi.end());
			} else if (st == 0xb && (int) msg.getNote() == 123) {
				doPanic();
			}
		}
	}

	std::string getStatusText() {
		int source = resolveSource();
		const char* srcName = (source == SRC_INPUT) ? "Input" : "Generated";
		int shape = effShapeIdx();
		int character = paramInt(CHARACTER_PARAM, 0, 7);
		return string::f("Step %d Bar %d %s %d bars %s %s",
			stepInBar + 1, barInPattern + 1, srcName, activeLength,
			kShapeNames[utClampi(shape, 0, 7)], kCharacterNames[utClampi(character, 0, 7)]);
	}

	void onReset() override {
		Module::onReset();
		pattern.clear();
		resetPosition();
		heldMidi.clear();
		panicLatched = false;
		gateTimerSec = 0.f;
		currentVelVolts = 0.f;
		currentPitchVolts = 0.f;
		currentChordVolts.clear();
		phaseSec = 0.0;
		extIntervalSec = 0.0;
		engineMode = ENGINE_STORED;
		lastCharacter = 0;
		activeLength = 1;
		activeDivision = 3;
	}

	void pushUndo(const std::string& name, json_t* oldJ) {
		if (!APP || !APP->history || !oldJ) { if (oldJ) json_decref(oldJ); return; }
		json_t* newJ = dataToJson();
		history::ModuleChange* h = new history::ModuleChange;
		h->moduleId = id;
		h->name = name;
		h->oldModuleJ = oldJ;
		h->newModuleJ = newJ;
		APP->history->push(h);
	}

	json_t* scaleToJson(const ScaleData& sc) {
		if (!sc.loaded) return nullptr;
		json_t* o = json_object();
		json_object_set_new(o, "name", json_string(sc.name.c_str()));
		json_object_set_new(o, "period", json_real(sc.period));
		json_t* arr = json_array();
		for (float d : sc.degrees) json_array_append_new(arr, json_real(d));
		json_object_set_new(o, "degrees", arr);
		return o;
	}
	bool jsonToScale(json_t* o, ScaleData& sc) {
		if (!o || !json_is_object(o)) return false;
		ScaleData tmp;
		tmp.loaded = true;
		json_t* nm = json_object_get(o, "name");
		if (nm && json_is_string(nm)) tmp.name = json_string_value(nm);
		json_t* degs = json_object_get(o, "degrees");
		if (!degs || !json_is_array(degs)) return false;
		size_t n = json_array_size(degs);
		if (n < 1 || n > 129) return false;
		for (size_t i = 0; i < n; i++) {
			json_t* v = json_array_get(degs, i);
			if (!v || !(json_is_real(v) || json_is_integer(v))) return false;
			float d = (float) json_number_value(v);
			if (!std::isfinite(d)) return false;
			tmp.degrees.push_back(d);
		}
		std::sort(tmp.degrees.begin(), tmp.degrees.end());
		tmp.degrees.erase(std::unique(tmp.degrees.begin(), tmp.degrees.end(),
			[](float a, float b) { return std::fabs(a - b) <= 0.001f; }), tmp.degrees.end());
		json_t* per = json_object_get(o, "period");
		tmp.period = (per && (json_is_real(per) || json_is_integer(per))) ? (float) json_number_value(per) : (tmp.degrees.empty() ? 1200.f : tmp.degrees.back());
		if (!(tmp.period > 0.f)) tmp.period = 1200.f;
		sc = tmp;
		return true;
	}

	json_t* dataToJson() override {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "formatVersion", json_integer(1));
		json_object_set_new(rootJ, "engineMode", json_integer(engineMode));
		json_object_set_new(rootJ, "midiChannel", json_integer(midiChannel));
		if (auto* mj = midiInput.toJson())
			json_object_set_new(rootJ, "midiInput", mj);
		if (customScale.loaded) {
			if (auto* sj = scaleToJson(customScale))
				json_object_set_new(rootJ, "customScale", sj);
		}
		json_t* pat = json_array();
		for (auto& st : pattern) {
			json_t* o = json_object();
			json_object_set_new(o, "i", json_integer(st.poolIndex));
			json_object_set_new(o, "v", json_real(st.volts));
			json_object_set_new(o, "g", json_boolean(st.gate));
			json_object_set_new(o, "vel", json_real(st.velocity));
			json_array_append_new(pat, o);
		}
		json_object_set_new(rootJ, "pattern", pat);
		return rootJ;
	}
	void dataFromJson(json_t* rootJ) override {
		if (!rootJ) return;
		json_t* v;
		if ((v = json_object_get(rootJ, "engineMode")) && json_is_integer(v))
			engineMode = utClampi((int) json_integer_value(v), 0, 1);
		if ((v = json_object_get(rootJ, "midiChannel")) && json_is_integer(v))
			midiChannel = utClampi((int) json_integer_value(v), 0, 16);
		if ((v = json_object_get(rootJ, "midiInput")))
			midiInput.fromJson(v);
		if ((v = json_object_get(rootJ, "customScale")))
			jsonToScale(v, customScale);
		pattern.clear();
		json_t* pat = json_object_get(rootJ, "pattern");
		if (pat && json_is_array(pat)) {
			size_t n = std::min(json_array_size(pat), (size_t) 192);
			for (size_t i = 0; i < n; i++) {
				json_t* o = json_array_get(pat, i);
				StoredStep st;
				if (o && json_is_object(o)) {
					json_t* f;
					if ((f = json_object_get(o, "i")) && json_is_integer(f)) st.poolIndex = (int) json_integer_value(f);
					if ((f = json_object_get(o, "v")) && json_is_number(f)) st.volts = utClampf((float) json_number_value(f), -10.f, 10.f);
					if ((f = json_object_get(o, "g"))) st.gate = json_is_true(f);
					if ((f = json_object_get(o, "vel")) && json_is_number(f)) st.velocity = utClamp01((float) json_number_value(f));
				}
				pattern.push_back(st);
			}
		}
		// Params were restored by the engine before this call (or by a preset);
		// sync state so character defaults are not reapplied over saved values.
		lastCharacter = paramInt(CHARACTER_PARAM, 0, 7);
		activeLength = paramInt(LENGTH_PARAM, 1, 4);
		activeDivision = paramInt(DIVISION_PARAM, 0, 6);
	}

	void exportConfigDialog() {
		json_t* rootJ = json_object();
		json_object_set_new(rootJ, "plugin", json_string("UltraTropic"));
		json_object_set_new(rootJ, "module", json_string("Ultra Tropic"));
		json_object_set_new(rootJ, "formatVersion", json_integer(1));
		json_object_set_new(rootJ, "data", dataToJson());
		// Also carry the current parameter values so a surface can move machines whole.
		json_t* pars = json_array();
		for (int i = 0; i < PARAMS_LEN; i++) {
			json_t* o = json_object();
			json_object_set_new(o, "id", json_integer(i));
			json_object_set_new(o, "value", json_real(params[i].getValue()));
			json_array_append_new(pars, o);
		}
		json_object_set_new(rootJ, "params", pars);
		char* path = osdialog_file(OSDIALOG_SAVE, NULL, "ultra-tropic-config.json", NULL);
		if (!path) { json_decref(rootJ); return; }
		FILE* f = std::fopen(path, "w");
		if (f) {
			char* js = json_dumps(rootJ, JSON_INDENT(2));
			if (js) { std::fputs(js, f); free(js); }
			std::fclose(f);
		}
		free(path);
		json_decref(rootJ);
	}
	bool importConfigDialog() {
		char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, NULL);
		if (!path) return false;
		json_error_t error;
		json_t* rootJ = json_load_file(path, 0, &error);
		free(path);
		if (!rootJ) return false;
		json_t* oldJ = dataToJson();
		json_t* pars = json_object_get(rootJ, "params");
		if (pars && json_is_array(pars)) {
			size_t n = json_array_size(pars);
			for (size_t i = 0; i < n; i++) {
				json_t* o = json_array_get(pars, i);
				if (!o || !json_is_object(o)) continue;
				json_t* idJ = json_object_get(o, "id");
				json_t* valJ = json_object_get(o, "value");
				if (idJ && json_is_integer(idJ) && valJ && json_is_number(valJ)) {
					int id = (int) json_integer_value(idJ);
					if (id >= 0 && id < PARAMS_LEN)
						params[id].setValue((float) json_number_value(valJ));
				}
			}
		}
		json_t* dataJ = json_object_get(rootJ, "data");
		if (dataJ && json_is_object(dataJ)) dataFromJson(dataJ);
		else dataFromJson(rootJ);
		pushUndo("import Ultra Tropic config", oldJ);
		return true;
	}
};

struct ReadOnlyTextField : ui::TextField {
	std::string lockedText;
	void setLockedText(const std::string& s) {
		if (lockedText == s) return;
		lockedText = s;
		setText(s);
	}
	void step() override {
		if (text != lockedText)
			setText(lockedText);
		ui::TextField::step();
	}
	void onSelectText(const SelectTextEvent& e) override { (void) e; }

	// Read-only status display: never become Rack's selected widget, because
	// while a ui::TextField is selected RackAccess disables its keyboard
	// commands, including Command+Enter for the module menu.
	void onButton(const ButtonEvent& e) override {
		if (e.button == GLFW_MOUSE_BUTTON_LEFT) {
			// Consuming with a NULL target makes EventState clear selectedWidget.
			e.consume(NULL);
			return;
		}
		if (e.button == GLFW_MOUSE_BUTTON_RIGHT && e.action == GLFW_PRESS) {
			// Right-clicking a read-only status display opens the module menu.
			if (ModuleWidget* mw = getAncestorOfType<ModuleWidget>()) {
				if (mw->module) {
					mw->createContextMenu();
					e.consume(this);
					return;
				}
			}
		}
		ui::TextField::onButton(e);
	}

	void onSelectKey(const SelectKeyEvent& e) override {
		// If this field was selected earlier, restore the module menu shortcut.
		bool menuKey = e.isKeyCommand(GLFW_KEY_ENTER, RACK_MOD_CTRL)
			|| e.isKeyCommand(GLFW_KEY_KP_ENTER, RACK_MOD_CTRL);
#if defined ARCH_MAC
		menuKey = menuKey || e.isKeyCommand(GLFW_KEY_ENTER, GLFW_MOD_CONTROL)
			|| e.isKeyCommand(GLFW_KEY_KP_ENTER, GLFW_MOD_CONTROL);
#endif
		if (e.action == GLFW_PRESS && menuKey) {
			APP->event->setSelectedWidget(NULL);
			if (ModuleWidget* mw = getAncestorOfType<ModuleWidget>())
				mw->createContextMenu();
			e.consume(this);
			return;
		}
		ui::TextField::onSelectKey(e);
	}
};


struct UltraTropicWidget : ModuleWidget {
	ReadOnlyTextField* statusField = NULL;

	void step() override {
		ModuleWidget::step();
		auto* m = dynamic_cast<UltraTropic*>(module);
		if (m && statusField) {
			std::string s = m->getStatusText();
			if (s != statusField->lockedText)
				statusField->setLockedText(s);
		}
	}

	UltraTropicWidget(UltraTropic* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/UltraTropic.svg")));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// Band 1 header: pitch source, run, panic, step light
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(45.f, 36.f), module, UltraTropic::PITCH_SOURCE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(110.f, 36.f), module, UltraTropic::RUN_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(165.f, 36.f), module, UltraTropic::PANIC_PARAM));
		addChild(createLightCentered<MediumLight<GreenLight>>(Vec(210.f, 36.f), module, UltraTropic::STEP_LIGHT));

		// Band 2 transport: tempo, division, length, swing
		addParam(createParamCentered<RoundBlackKnob>(Vec(50.f, 72.f), module, UltraTropic::TEMPO_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(130.f, 72.f), module, UltraTropic::DIVISION_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(205.f, 72.f), module, UltraTropic::LENGTH_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(285.f, 72.f), module, UltraTropic::SWING_PARAM));

		// Status field (tabbable locked text) after the transport band
		statusField = createWidget<ReadOnlyTextField>(Vec(20.f, 92.f));
		statusField->box.size = Vec(380.f, 20.f);
		statusField->placeholder = "Step Bar status";
		statusField->setLockedText(module ? module->getStatusText() : "Step 1 Bar 1 Generated 1 bars Up Neutral");
		addChild(statusField);

		// Band 3 pattern: shape, character, density, probability, randomness, mutation
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(45.f, 132.f), module, UltraTropic::SHAPE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(115.f, 132.f), module, UltraTropic::CHARACTER_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(185.f, 132.f), module, UltraTropic::DENSITY_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(255.f, 132.f), module, UltraTropic::PROBABILITY_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(325.f, 132.f), module, UltraTropic::RANDOMNESS_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(390.f, 132.f), module, UltraTropic::MUTATION_PARAM));

		// Band 4 pattern actions: shift, shift bars, lock, regenerate, reset
		addParam(createParamCentered<CKSS>(Vec(45.f, 166.f), module, UltraTropic::PATTERN_SHIFT_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(120.f, 166.f), module, UltraTropic::PATTERN_SHIFT_BARS_PARAM));
		addParam(createParamCentered<CKSS>(Vec(190.f, 166.f), module, UltraTropic::LOCK_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(260.f, 166.f), module, UltraTropic::REGENERATE_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(330.f, 166.f), module, UltraTropic::RESET_BUTTON_PARAM));

		// Band 5 pitch: root, scale, octave range, octave shift, chord mode
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(45.f, 200.f), module, UltraTropic::ROOT_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(115.f, 200.f), module, UltraTropic::SCALE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(185.f, 200.f), module, UltraTropic::OCTAVE_RANGE_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(255.f, 200.f), module, UltraTropic::OCTAVE_SHIFT_PARAM));
		addParam(createParamCentered<CKSS>(Vec(330.f, 200.f), module, UltraTropic::CHORD_MODE_PARAM));

		// Band 6 transpose cluster + chord type
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(50.f, 234.f), module, UltraTropic::TRANSPOSE_PARAM));
		addParam(createParamCentered<CKSS>(Vec(110.f, 234.f), module, UltraTropic::TRANSPOSE_UNIT_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(155.f, 234.f), module, UltraTropic::TRANSPOSE_UP_PARAM));
		addParam(createParamCentered<VCVButton>(Vec(190.f, 234.f), module, UltraTropic::TRANSPOSE_DOWN_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(250.f, 234.f), module, UltraTropic::TRANSPOSE_CV_ATTEN_PARAM));
		addParam(createParamCentered<RoundBlackSnapKnob>(Vec(330.f, 234.f), module, UltraTropic::CHORD_TYPE_PARAM));

		// Band 7 performance: gate length, tie, velocity
		addParam(createParamCentered<RoundBlackKnob>(Vec(70.f, 268.f), module, UltraTropic::GATE_LENGTH_PARAM));
		addParam(createParamCentered<CKSS>(Vec(140.f, 268.f), module, UltraTropic::TIE_PARAM));
		addParam(createParamCentered<RoundBlackKnob>(Vec(215.f, 268.f), module, UltraTropic::VELOCITY_PARAM));

		// Jacks row 1
		addInput(createInputCentered<PJ301MPort>(Vec(32.f, 302.f), module, UltraTropic::IN_CLOCK));
		addInput(createInputCentered<PJ301MPort>(Vec(84.f, 302.f), module, UltraTropic::IN_RUN));
		addInput(createInputCentered<PJ301MPort>(Vec(136.f, 302.f), module, UltraTropic::IN_RESET));
		addInput(createInputCentered<PJ301MPort>(Vec(188.f, 302.f), module, UltraTropic::IN_GATE));
		addInput(createInputCentered<PJ301MPort>(Vec(240.f, 302.f), module, UltraTropic::IN_PITCH));
		addInput(createInputCentered<PJ301MPort>(Vec(292.f, 302.f), module, UltraTropic::IN_REGENERATE));
		addInput(createInputCentered<PJ301MPort>(Vec(344.f, 302.f), module, UltraTropic::IN_TEMPO_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(396.f, 302.f), module, UltraTropic::IN_TRANSPOSE_CV));
		// Jacks row 2
		addInput(createInputCentered<PJ301MPort>(Vec(32.f, 334.f), module, UltraTropic::IN_LENGTH_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(84.f, 334.f), module, UltraTropic::IN_DIVISION_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(136.f, 334.f), module, UltraTropic::IN_DENSITY_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(188.f, 334.f), module, UltraTropic::IN_PROBABILITY_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(240.f, 334.f), module, UltraTropic::IN_RANDOMNESS_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(292.f, 334.f), module, UltraTropic::IN_SWING_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(344.f, 334.f), module, UltraTropic::IN_OCTAVE_SHIFT_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(396.f, 334.f), module, UltraTropic::IN_MUTATION_CV));
		// Jacks row 3: remaining CV inputs, then outputs
		addInput(createInputCentered<PJ301MPort>(Vec(32.f, 366.f), module, UltraTropic::IN_DIRECTION_CV));
		addInput(createInputCentered<PJ301MPort>(Vec(84.f, 366.f), module, UltraTropic::IN_VELOCITY_CV));
		addOutput(createOutputCentered<PJ301MPort>(Vec(136.f, 366.f), module, UltraTropic::OUT_PITCH));
		addOutput(createOutputCentered<PJ301MPort>(Vec(188.f, 366.f), module, UltraTropic::OUT_GATE));
		addOutput(createOutputCentered<PJ301MPort>(Vec(240.f, 366.f), module, UltraTropic::OUT_VELOCITY));
		addOutput(createOutputCentered<PJ301MPort>(Vec(292.f, 366.f), module, UltraTropic::OUT_EOC));
		addOutput(createOutputCentered<PJ301MPort>(Vec(344.f, 366.f), module, UltraTropic::OUT_CLOCK));
	}

	void appendContextMenu(Menu* menu) override {
		auto* m = dynamic_cast<UltraTropic*>(module);
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createSubmenuItem("Pattern engine", m->engineMode == UltraTropic::ENGINE_LIVE ? "Live algorithmic" : "Stored pattern", [=](Menu* sub) {
			sub->addChild(createMenuItem("Stored pattern", m->engineMode == UltraTropic::ENGINE_STORED ? "On" : "", [=]() { m->engineMode = UltraTropic::ENGINE_STORED; m->pattern.clear(); }));
			sub->addChild(createMenuItem("Live algorithmic", m->engineMode == UltraTropic::ENGINE_LIVE ? "On" : "", [=]() { m->engineMode = UltraTropic::ENGINE_LIVE; m->reseedLiveState(); }));
		}));
		menu->addChild(createSubmenuItem("MIDI input device", m->midiInput.getDeviceName(m->midiInput.deviceId), [=](Menu* sub) {
			appendMidiMenu(sub, &m->midiInput);
		}));
		menu->addChild(createSubmenuItem("MIDI channel", m->midiChannel == 0 ? "Omni" : string::f("%d", m->midiChannel), [=](Menu* sub) {
			sub->addChild(createMenuItem("Omni (any channel)", m->midiChannel == 0 ? "On" : "", [=]() { m->midiChannel = 0; }));
			for (int c = 1; c <= 16; c++) {
				sub->addChild(createMenuItem(string::f("Channel %d", c), m->midiChannel == c ? "On" : "", [=]() { m->midiChannel = c; }));
			}
		}));
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Load custom Scala scale (.scl)...", "", [=]() { loadCustomScaleDialog(m); }));
		menu->addChild(createMenuItem("Export config JSON...", "", [=]() { m->exportConfigDialog(); }));
		menu->addChild(createMenuItem("Import config JSON...", "", [=]() { m->importConfigDialog(); }));
	}

	static void loadCustomScaleDialog(UltraTropic* m) {
		char* path = osdialog_file(OSDIALOG_OPEN, NULL, NULL, NULL);
		if (!path) return;
		FILE* f = std::fopen(path, "r");
		if (!f) { free(path); return; }
		std::string text;
		char buf[4096];
		size_t n;
		while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
			text.append(buf, n);
		std::fclose(f);
		free(path);
		ScaleData sc;
		std::string error;
		if (parseScalaText(text, sc, error)) {
			sc.loaded = true;
			m->customScale = sc;
			m->pattern.clear();
			m->params[UltraTropic::SCALE_PARAM].setValue(27.f);
		}
	}
};

Model* modelUltraTropic = createModel<UltraTropic, UltraTropicWidget>("UltraTropic");
