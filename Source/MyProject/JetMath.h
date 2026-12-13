#pragma once

#include <cmath>
#include <cstdint>

/**
 * Phase 22b: the F-35B's flight model, engine-independent (unit tests: SourceArt/Tools/phase22/tests/test_jet_math.cpp).
 * Published numbers (Prompts/Phase22_F35B.md): span 10.7 m, wing 42.7 m^2, empty 14,650 kg, internal fuel 5,940 kg,
 * F135-PW-600 about 125 kN dry / 178 kN with afterburner, 180 kN (40,500 lbf) in the vertical mode (lift fan ~89 kN,
 * three-bearing swivel nozzle ~80 kN, two roll posts ~8.7 kN each); the nozzle turns 95 deg in 2.5 s; 7 g.
 *
 * Frame: metres, seconds; right-handed world with x forward (Unreal x), y LEFT (Unreal -y), z up. The pawn converts.
 * Two modes, as on the real aircraft:
 *  - conventional (CTOL): throttle = thrust, stick = roll / pitch rate (fly-by-wire), pedals = yaw;
 *  - STOVL (the lift fan doors open): the "unified control laws" - throttle keys = longitudinal speed command, stick
 *    fore/aft = vertical speed (flight path), stick sideways = lateral speed in the hover / bank angle at speed,
 *    pedals = turn rate. Letting go holds speed and height. The thrust needed is split between the lift fan, the
 *    swivelling nozzle and the roll posts; if it is more than 180 kN, the aircraft sinks (too heavy to hover).
 */
namespace JetMath
{
	constexpr float G = 9.80665f;
	constexpr float KnToMs = 0.514444f;
	constexpr float FtPerM = 3.28084f;
	constexpr float WingArea = 42.7f;
	constexpr float EmptyKg = 14650.f;
	constexpr float FuelMaxKg = 5940.f;
	constexpr float MilThrustN = 125000.f;
	constexpr float ABThrustN = 178000.f;
	constexpr float VertThrustN = 180000.f;
	constexpr float FanMaxN = 89000.f;
	constexpr float RollPostN = 8700.f;
	constexpr float NozzleMaxDeg = 95.f;
	constexpr float NozzleRateDegS = 95.f / 2.5f;
	constexpr float MaxG = 7.f;
	constexpr float GearHeightM = 1.85f;       // the axis above the ground on its wheels
	constexpr float StovlMaxKn = 250.f;        // the lift system may be opened below this
	constexpr float ConvertMinKn = 110.f;      // closing the lift system needs wing-borne speed
	constexpr float HoverSpeedKn = 40.f;       // below this the sideways stick translates instead of banking

	struct V3
	{
		float X = 0, Y = 0, Z = 0;
		V3() = default;
		V3(float x, float y, float z) : X(x), Y(y), Z(z) {}
		V3 operator+(const V3& o) const { return { X + o.X, Y + o.Y, Z + o.Z }; }
		V3 operator-(const V3& o) const { return { X - o.X, Y - o.Y, Z - o.Z }; }
		V3 operator*(float s) const { return { X * s, Y * s, Z * s }; }
		V3 operator-() const { return { -X, -Y, -Z }; }
		V3& operator+=(const V3& o) { X += o.X; Y += o.Y; Z += o.Z; return *this; }
		float Dot(const V3& o) const { return X * o.X + Y * o.Y + Z * o.Z; }
		V3 Cross(const V3& o) const { return { Y * o.Z - Z * o.Y, Z * o.X - X * o.Z, X * o.Y - Y * o.X }; }
		float Len() const { return std::sqrt(X * X + Y * Y + Z * Z); }
		V3 Norm() const { const float L = Len(); return L > 1e-6f ? (*this) * (1.f / L) : V3(1, 0, 0); }
	};

	struct Q4
	{
		float W = 1, X = 0, Y = 0, Z = 0;
		Q4 operator*(const Q4& b) const
		{
			return { W * b.W - X * b.X - Y * b.Y - Z * b.Z, W * b.X + X * b.W + Y * b.Z - Z * b.Y,
				W * b.Y - X * b.Z + Y * b.W + Z * b.X, W * b.Z + X * b.Y - Y * b.X + Z * b.W };
		}
		V3 Rotate(const V3& v) const
		{
			const V3 u(X, Y, Z);
			const V3 t = u.Cross(v) * 2.f;
			return v + t * W + u.Cross(t);
		}
		void Normalize()
		{
			const float L = std::sqrt(W * W + X * X + Y * Y + Z * Z);
			W /= L; X /= L; Y /= L; Z /= L;
		}
		static Q4 Axis(const V3& a, float rad)
		{
			const V3 n = a.Norm();
			const float s = std::sin(rad * 0.5f);
			return { std::cos(rad * 0.5f), n.X * s, n.Y * s, n.Z * s };
		}
		/** heading (deg, clockwise from +x seen from above, i.e. toward -y = Unreal +Y), pitch (nose up +), bank (right wing down +) */
		static Q4 FromHPB(float HeadDeg, float PitchDeg, float BankDeg)
		{
			const float d = 3.14159265f / 180.f;
			return Axis({ 0, 0, 1 }, -HeadDeg * d) * Axis({ 0, 1, 0 }, -PitchDeg * d) * Axis({ 1, 0, 0 }, BankDeg * d);
		}
	};

	inline float Clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
	inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
	inline float ToDeg(float r) { return r * 57.2957795f; }
	inline float ToRad(float d) { return d * 0.01745329f; }
	inline float Approach(float v, float target, float maxStep)
	{
		const float d = target - v;
		return v + (d > maxStep ? maxStep : (d < -maxStep ? -maxStep : d));
	}

	inline float AirDensity(float AltM) { return 1.225f * std::exp(-Clamp(AltM, 0.f, 20000.f) / 8500.f); }
	inline float SoundSpeed(float AltM) { return Clamp(340.3f - 0.0041f * AltM, 295.f, 340.3f); }

	/** Lift coefficient against angle of attack (rad): linear to ~1.6, stall past 28 deg (the F-35 keeps a little lift beyond). */
	inline float LiftCoef(float AlphaRad)
	{
		const float a = std::fabs(AlphaRad), s = AlphaRad < 0 ? -1.f : 1.f;
		const float stall = ToRad(28.f);
		if (a <= stall)
		{
			return s * 3.3f * a;
		}
		return s * Clamp(3.3f * stall - (a - stall) * 2.2f, 0.55f, 2.f);
	}
	inline bool IsStalled(float AlphaRad) { return std::fabs(AlphaRad) > ToRad(28.f); }

	/** Drag coefficient: parasite (gear, open lift system, open bays) + induced + a transonic rise. */
	inline float DragCoef(float CL, float Mach, bool bGear, float DoorsOpen, bool bBay)
	{
		float cd = 0.021f + 0.115f * CL * CL + (bGear ? 0.022f : 0.f) + 0.03f * DoorsOpen + (bBay ? 0.01f : 0.f);
		if (Mach > 0.85f)
		{
			cd += 0.045f * Clamp((Mach - 0.85f) / 0.2f, 0.f, 1.f) - 0.008f * Clamp((Mach - 1.2f) / 0.4f, 0.f, 1.f);
		}
		return cd;
	}

	/** Engine thrust for a spool setting 0..1.15 (1 = military power, above = afterburner); thinner air gives less. */
	inline float EngineThrustN(float Spool, float AltM)
	{
		const float s = Clamp(Spool, 0.f, 1.15f);
		const float t = s <= 1.f ? MilThrustN * (0.06f + 0.94f * s * s) : MilThrustN + (ABThrustN - MilThrustN) * (s - 1.f) / 0.15f;
		return t * std::pow(AirDensity(AltM) / 1.225f, 0.7f);
	}

	/** Fuel flow (kg/s): dry ~0.09 kg/N/h, afterburner ~0.19, the lift system a little better per newton (fan). */
	inline float FuelFlowKgS(float ThrustN, bool bAfterburner, bool bLiftSystem)
	{
		const float sfc = bAfterburner ? 0.19f : (bLiftSystem ? 0.065f : 0.09f);
		return ThrustN * sfc / 3600.f + 0.12f;
	}

	/** The split of a wanted vertical / forward thrust (N) over the lift system. Returns the nozzle angle (deg, 0 = aft,
	 *  90 = down), the fan share and how much of the request is met (0..1). */
	struct FSplit { float NozzleDeg = 0, FanN = 0, NozzleN = 0, PostsN = 0, Met = 1, TotalN = 0, FwdN = 0; };
	/** The nozzle cannot push backward (95 deg at most): pass WantFwdN >= 0 (slowing down is done by pitching the
	 *  lift vector back, see StepOnce). Over the cap the forward push gives way first, then the lift. */
	inline FSplit SplitLift(float WantUpN, float WantFwdN, float DoorsOpen)
	{
		FSplit s;
		const float up = WantUpN > 0.f ? WantUpN : 0.f;
		float fwd = WantFwdN > 0.f ? WantFwdN : 0.f;
		const float cap = Lerp(ABThrustN, VertThrustN, DoorsOpen);
		// the fan and roll posts give lift in proportion to the engine's lift share; the nozzle the rest and all the push
		const float fixedUp = up * (0.49f + 0.096f) * DoorsOpen, nozUp = up - fixedUp;
		const float room = cap - fixedUp;
		if (room <= nozUp)
		{
			fwd = 0.f;
		}
		else
		{
			const float maxFwd = std::sqrt(room * room - nozUp * nozUp);
			fwd = fwd < maxFwd ? fwd : maxFwd;
		}
		s.FanN = up * 0.49f * DoorsOpen;
		s.PostsN = up * 0.096f * DoorsOpen;
		s.NozzleN = std::sqrt(nozUp * nozUp + fwd * fwd);
		s.FwdN = fwd;
		s.NozzleDeg = Clamp(ToDeg(std::atan2(nozUp, fwd)), 0.f, NozzleMaxDeg);
		s.TotalN = s.FanN + s.PostsN + s.NozzleN;
		if (s.TotalN > cap)
		{
			const float k = cap / s.TotalN;
			s.Met = k;
			s.FanN *= k; s.PostsN *= k; s.NozzleN *= k; s.FwdN *= k; s.TotalN = cap;
		}
		return s;
	}

	/** Heaviest weight (kg) that can still hover (with 3 % margin for control). */
	inline float MaxHoverKg() { return VertThrustN / (G * 1.03f); }

	struct FInput
	{
		float Pitch = 0;     // stick fore/aft, +1 = pull (nose up / climb)
		float Roll = 0;      // stick sideways, +1 = right
		float Yaw = 0;       // pedals, +1 = right
		float Throttle = 0;  // CTOL: 0..1.15 lever; STOVL: unused (SpeedCmdKn)
		float SpeedCmdKn = 0;// STOVL longitudinal speed command (relative to the reference, e.g. the ship)
		bool bBrake = false;
	};

	struct FGround
	{
		bool bHas = false;   // a surface below within reach
		float Z = -1e9f;     // its height (m)
		V3 Vel;              // its velocity (a moving deck)
		bool bWater = false; // the sea (landing there ends the flight)
		V3 RefVel;           // STOVL hover reference velocity (the ship's when near it, else zero)
	};

	struct FState
	{
		V3 Pos, Vel;
		Q4 Att;
		V3 Rates;            // p (roll right +), q (pitch up +), r (yaw right +), rad/s
		float Spool = 0.f;
		float NozzleDeg = 0.f;
		float DoorsOpen = 0.f;
		bool bStovl = false;
		bool bGearDown = true;
		bool bOnGround = true;
		bool bBayOpen = false;
		float FuelKg = FuelMaxKg * 0.5f;
		float StoresKg = 0.f;
		// outputs for the HUD and the effects
		float AlphaDeg = 0, LoadG = 1, MachNo = 0, ThrustN = 0, FanN = 0, LiftMet = 1;
		bool bStall = false;
		float TouchdownMs = 0;   // the last touchdown's sink rate (m/s)
		bool bCrashed = false;
		bool bLanded = false;    // set on a touchdown this step

		float MassKg() const { return EmptyKg + FuelKg + StoresKg; }
		V3 Fwd() const { return Att.Rotate({ 1, 0, 0 }); }
		V3 Left() const { return Att.Rotate({ 0, 1, 0 }); }
		V3 Up() const { return Att.Rotate({ 0, 0, 1 }); }
		float HeadingDeg() const { const V3 f = Fwd(); float h = ToDeg(std::atan2(-f.Y, f.X)); return h < 0 ? h + 360.f : h; }
		float PitchDeg() const { return ToDeg(std::asin(Clamp(Fwd().Z, -1.f, 1.f))); }
		float BankDeg() const { const V3 r = -Left(); return ToDeg(std::atan2(-r.Z, Up().Z)); }
	};

	/** Body rates toward the commanded ones (first order), then integrate the attitude. */
	inline void TurnBody(FState& s, const V3& WantRates, float Dt, float Tau = 0.18f)
	{
		const float k = Clamp(Dt / Tau, 0.f, 1.f);
		s.Rates = s.Rates + (WantRates - s.Rates) * k;
		const V3 w(s.Rates.X, -s.Rates.Y, -s.Rates.Z);   // body angular velocity in the y-left frame
		const float a = w.Len() * Dt;
		if (a > 1e-7f)
		{
			s.Att = s.Att * Q4::Axis(w, a);
			s.Att.Normalize();
		}
	}

	/** One step (call with Dt <= 1/60 s; Step() splits longer frames). */
	inline void StepOnce(FState& s, const FInput& in, const FGround& gnd, float Dt)
	{
		const float m = s.MassKg();
		const float alt = s.Pos.Z;
		const float rho = AirDensity(alt);
		const V3 air = s.Vel;   // no wind
		const float V = air.Len();
		s.MachNo = V / SoundSpeed(alt);
		const float qdyn = 0.5f * rho * V * V;
		const V3 f = s.Fwd(), up = s.Up(), left = s.Left();
		// angle of attack and sideslip in the body frame
		const float vx = air.Dot(f), vz = air.Dot(up), vy = air.Dot(left);
		const float alpha = V > 1.f ? std::atan2(-vz, vx > 0.1f ? vx : 0.1f) : 0.f;
		const float beta = V > 1.f ? std::atan2(vy, vx > 0.1f ? vx : 0.1f) : 0.f;
		s.AlphaDeg = ToDeg(alpha);
		s.bStall = IsStalled(alpha) && V > 15.f;
		const float CL = LiftCoef(alpha);
		const float CD = DragCoef(CL, s.MachNo, s.bGearDown, s.DoorsOpen, s.bBayOpen);
		V3 aero;
		if (V > 0.5f)
		{
			const V3 vd = air * (1.f / V);
			V3 liftDir = vd.Cross(left).Norm();     // perpendicular to the flow, toward the body's up side
			if (liftDir.Dot(up) < 0) liftDir = -liftDir;
			aero = liftDir * (qdyn * WingArea * CL) - vd * (qdyn * WingArea * CD) - left * (qdyn * WingArea * 0.6f * beta);
		}
		const V3 grav(0, 0, -G * m);
		// lift system doors follow the mode (4 s)
		s.DoorsOpen = Approach(s.DoorsOpen, s.bStovl ? 1.f : 0.f, Dt / 4.f);
		V3 thrust;
		const float auth = Clamp((V - 25.f) / 60.f, 0.f, 1.f);
		V3 wantRates;
		if (!s.bStovl || s.DoorsOpen < 0.95f)
		{
			// ---------------- conventional: the lever sets the spool, the nozzle swings back to 0
			s.Spool = Approach(s.Spool, Clamp(in.Throttle, 0.f, 1.15f), Dt * (in.Throttle > s.Spool ? 0.45f : 0.6f));
			s.NozzleDeg = Approach(s.NozzleDeg, s.bStovl ? s.NozzleDeg : 0.f, NozzleRateDegS * Dt);
			const float T = EngineThrustN(s.Spool, alt);
			const float nz = ToRad(s.NozzleDeg);
			thrust = f * (T * std::cos(nz)) + up * (T * std::sin(nz));
			s.ThrustN = T;
			s.FanN = 0.f;
			// fly-by-wire rate commands; the pitch rate backs off near 7 g and past 26 deg alpha
			const float n = aero.Dot(up) / (m * G);
			float qcmd = in.Pitch * ToRad(22.f) * (0.25f + 0.75f * auth);
			if ((n > MaxG - 0.3f && qcmd > 0) || (s.AlphaDeg > 26.f && qcmd > 0)) qcmd *= 0.1f;
			wantRates = { in.Roll * ToRad(160.f) * (0.2f + 0.8f * auth), qcmd, in.Yaw * ToRad(10.f) * (0.3f + 0.7f * auth) };
			// coordination: the nose follows the turn (no sideslip), the flow weathervanes the nose at speed
			wantRates.Z += -beta * 1.5f * auth;
			if (!s.bOnGround)
			{
				// Preserve the game's neutral-stick pitch hold outside a stall.
				if (s.bStall) wantRates.Y -= alpha * 0.7f * auth;
			}
		}
		else
		{
			// ---------------- STOVL unified control laws
			const V3 heading = V3(f.X, f.Y, 0).Norm();
			const V3 side = V3(0, 0, 1).Cross(heading);   // left
			const V3 rel = s.Vel - gnd.RefVel;
			const float fwdNow = rel.Dot(heading), latNow = rel.Dot(side), vzNow = s.Vel.Z;
			const float spdKn = fwdNow / KnToMs;
			const bool bHover = std::fabs(spdKn) < HoverSpeedKn;
			const float vzCmd = in.Pitch * Lerp(5.f, 25.f, Clamp((spdKn - 40.f) / 160.f, 0.f, 1.f));
			const float latCmd = bHover ? -in.Roll * 15.f * KnToMs : 0.f;
			const float aFwd = Clamp((in.SpeedCmdKn * KnToMs - fwdNow) * 0.6f, -3.5f, 3.5f);
			const float aLat = bHover ? Clamp((latCmd - latNow) * 0.8f, -3.f, 3.f) : 0.f;
			const float aVert = Clamp((vzCmd - vzNow) * 2.f, -4.f, 4.f);
			const V3 want = heading * aFwd + side * aLat + V3(0, 0, aVert);
			// force the lift system must give, after gravity and the wing
			const V3 need = want * m - grav - aero;
			float needUp = need.Z, needFwd = need.Dot(heading);
			const float needLat = need.Dot(side);
			const float wingUp = aero.Z;
			// A stationary player can request a vertical hop from a landing spot.
			const bool liftFromSpot = in.Pitch > 0.f && in.SpeedCmdKn == 0.f && std::fabs(fwdNow) < 0.5f && !in.bBrake;
			if (s.bOnGround && !liftFromSpot)
			{
				// the short take-off run: full power along the deck, the lift system only unloads the wheels
				needFwd = in.SpeedCmdKn * KnToMs > fwdNow + 0.5f ? 1e7f : needFwd;
				const float keep = 0.95f * m * G - (wingUp > 0.f ? wingUp : 0.f);
				needUp = Clamp(needUp, 0.f, Clamp(keep, 0.f, 0.6f * VertThrustN));
			}
			// slowing down: the nozzle stops at 95 deg, so the aircraft pitches up and tilts the lift vector back (12 deg at most)
			float backN = 0.f;
			if (needFwd < 0.f)
			{
				backN = std::fmin(-needFwd, (needUp > 0.f ? needUp : 0.f) * std::tan(ToRad(12.f)));
				needFwd = 0.f;
			}
			FSplit sp = SplitLift(needUp, needFwd, s.DoorsOpen);
			s.NozzleDeg = Approach(s.NozzleDeg, backN > 1.f ? NozzleMaxDeg : sp.NozzleDeg, NozzleRateDegS * Dt);
			const float nz = ToRad(s.NozzleDeg);
			// the nozzle pushes along its real angle; while it swings, the vertical part is kept (height first)
			const float nozUp = sp.NozzleN * std::sin(ToRad(sp.NozzleDeg));
			float noz = sp.NozzleN;
			if (std::sin(nz) > 0.35f)
			{
				noz = std::fmin(nozUp / std::sin(nz), sp.NozzleN * 1.6f);
			}
			const float k = sp.Met < 1.f ? sp.Met : 1.f;
			thrust = V3(0, 0, sp.FanN + sp.PostsN + noz * std::sin(nz)) + heading * (noz * std::cos(nz) - backN * k);
			s.ThrustN = sp.FanN + sp.PostsN + noz + backN * k;
			s.FanN = sp.FanN;
			s.LiftMet = sp.Met;
			s.Spool = Clamp(s.ThrustN / VertThrustN, 0.f, 1.f);
			// attitude: wings level in the hover (lateral by the roll posts / a small bank), bank to turn at speed;
			// the nose comes up as the lift vector tilts back to slow down
			// +Roll means right.  "side" is left in this coordinate frame, hence the minus sign:
			// a rightward translation needs a right-wing-down bank, not the opposite.
			const float bankWant = bHover ? Clamp(-ToDeg(std::atan2(needLat, needUp > 1 ? needUp : 1.f)), -8.f, 8.f) : in.Roll * 30.f;
			const float tilt = needUp > 1.f ? ToDeg(std::atan2(backN, needUp)) : 0.f;
			const float pitchWant = (bHover ? 4.f : Clamp(4.f + ToDeg(std::atan2(s.Vel.Z, fwdNow > 1 ? fwdNow : 1.f)) * 0.6f, -10.f, 15.f)) + tilt;
			// lateral push from the roll posts / bank (small, so the hover stays wings level)
			if (bHover) thrust += side * Clamp(needLat, -15000.f, 15000.f);
			const float bankNow = s.BankDeg(), pitchNow = s.PitchDeg();
			const float turn = bHover ? in.Yaw * ToRad(20.f) : (in.Yaw * ToRad(8.f) + (V > 20 ? G * std::tan(ToRad(bankNow)) / V : 0.f));
			wantRates = { ToRad(Clamp((bankWant - bankNow) * 2.f, -60.f, 60.f)), ToRad(Clamp((pitchWant - pitchNow) * 1.5f, -15.f, 15.f)),
				0.f };
			// the yaw rate is about the vertical: in the body this is mostly r (small bank)
			wantRates.Z = turn * std::cos(ToRad(bankNow));
			wantRates.Y += turn * std::sin(ToRad(bankNow));
		}
		// ground contact: nose wheel steering on the pedals, no roll, the nose stays on the ground until rotation
		V3 F = aero + thrust + grav;
		s.bLanded = false;
		if (s.bOnGround)
		{
			const V3 rel = s.Vel - gnd.Vel;
			const V3 hdg = V3(f.X, f.Y, 0).Norm();
			const float along = rel.Dot(hdg);
			const V3 side = V3(0, 0, 1).Cross(hdg);
			const float lat = rel.Dot(side);
			const float mu = in.bBrake ? 0.45f : 0.025f;
			const float normalF = -F.Z > 0.f ? -F.Z : 0.f;
			const float fr = std::fabs(along) > 0.05f ? (along > 0 ? -1.f : 1.f) * mu * normalF : -along * m / Dt * 0.5f;
			F += hdg * fr + side * (-lat * m * 2.f);
			if (F.Z < 0.f) F.Z = 0.f;
			wantRates.X = 0.f;
			s.Rates.X = 0.f;
			const float rot = s.PitchDeg();
			if (rot <= 0.1f && wantRates.Y < 0.f) wantRates.Y = 0.f;
			const float steer = Clamp(along / 8.f, -1.f, 1.f);
			wantRates.Z = in.Yaw * ToRad(25.f) * steer + (s.bStovl ? in.Yaw * ToRad(15.f) * (1.f - std::fabs(steer)) : 0.f);
		}
		TurnBody(s, wantRates, Dt);
		const V3 acc = F * (1.f / m);
		s.LoadG = (F - grav).Dot(s.Up()) / (m * G);
		s.Vel += acc * Dt;
		s.Pos += s.Vel * Dt;
		// fuel
		s.FuelKg = s.FuelKg - FuelFlowKgS(s.ThrustN, s.Spool > 1.01f, s.DoorsOpen > 0.5f) * Dt;
		if (s.FuelKg < 0.f)
		{
			s.FuelKg = 0.f;
		}
		// touching the surface below
		if (gnd.bHas)
		{
			const float wheelZ = s.Pos.Z - GearHeightM;
			if (wheelZ <= gnd.Z)
			{
				const float sink = -(s.Vel.Z - gnd.Vel.Z);
				if (!s.bOnGround)
				{
					s.TouchdownMs = sink;
					s.bLanded = true;
					if (gnd.bWater || !s.bGearDown || sink > 7.f || std::fabs(s.BankDeg()) > 25.f)
					{
						s.bCrashed = true;
					}
				}
				s.Pos.Z = gnd.Z + GearHeightM;
				s.Vel.Z = gnd.Vel.Z;
				s.bOnGround = true;
				// level the wings and settle the nose on the ground
				const float pitch = s.PitchDeg();
				if (pitch < 0.f || (pitch > 0.f && s.Rates.Y <= 0.f))
				{
					const float d = pitch < 0.f ? -pitch : -std::fmin(pitch, 8.f * Dt);
					s.Att = Q4::FromHPB(s.HeadingDeg(), pitch + d, 0.f);
				}
				else
				{
					s.Att = Q4::FromHPB(s.HeadingDeg(), pitch, 0.f);
				}
			}
			else if (wheelZ > gnd.Z + 0.25f)
			{
				s.bOnGround = false;
			}
		}
		else
		{
			s.bOnGround = false;
		}
	}

	inline void Step(FState& s, const FInput& in, const FGround& gnd, float Dt)
	{
		// Tick may call us with zero (for example while a world is pausing).  Apart from doing
		// needless work that used to divide the ground-friction term by zero.
		if (!(Dt > 0.f))
		{
			return;
		}
		s.bLanded = false;
		int n = static_cast<int>(std::ceil(Dt / (1.f / 120.f)));
		n = n < 1 ? 1 : (n > 24 ? 24 : n);
		bool bLandedAny = false;
		for (int i = 0; i < n; ++i)
		{
			FGround g = gnd;
			g.Z = gnd.Z + gnd.Vel.Z * (Dt / n) * i;
			StepOnce(s, in, g, Dt / n);
			bLandedAny = bLandedAny || s.bLanded;
		}
		s.bLanded = bLandedAny;
	}

	/** The glide slope / approach advice for the HUD: distance (m) and height (m) above the deck spot. */
	inline float SinkAdvice(float HeightM) { return HeightM > 30.f ? 3.f : (HeightM > 8.f ? 1.5f : 0.8f); }
}
