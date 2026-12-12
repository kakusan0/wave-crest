// v0.31.1: a way by sea to a point picked on the world map (the set point of free sailing) that keeps off the land.
// Plain C++ (no Unreal types) so the unit tests can build it alone (SourceArt/Tools/phase16/tests/test_sea_path.cpp).
//
// How: the land polygons of the world map (Natural Earth 1:50m, land_50m.bin) are rasterised on a lon/lat grid over
// the box around the ship and the point (scanlines, even-odd per polygon so lakes stay water), A* finds the cheapest
// 8-connected way over water cells, then the way is pulled straight (a waypoint is dropped while the line to the next
// one stays on water) and long legs are cut into pieces so a great-circle leg stays near the straight line on the grid.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <queue>
#include <vector>

namespace SeaPathMath
{
	struct FLL { double Lon = 0.0, Lat = 0.0; };

	/** land polygons: lon/lat pairs, rings one after another (the first ring of a polygon is its outline, the rest holes) */
	struct FLandPolys
	{
		struct FPoly { float MinLon, MinLat, MaxLon, MaxLat; int32_t FirstV; std::vector<int32_t> Rings; };
		std::vector<float> V;   // lon, lat, lon, lat, ...
		std::vector<FPoly> P;
	};

	/** the land on a grid: Land[j * NX + i] for the cell whose centre is (Lon0 + (i + .5) * DLon, Lat0 + (j + .5) * DLat) */
	struct FGrid
	{
		double Lon0 = 0.0, Lat0 = 0.0, DLon = 1.0, DLat = 1.0;
		int NX = 0, NY = 0;
		std::vector<uint8_t> Land;
		bool Valid() const { return NX > 0 && NY > 0 && (int)Land.size() == NX * NY; }
		bool Inside(double Lon, double Lat) const { return Lon >= Lon0 && Lat >= Lat0 && Lon < Lon0 + NX * DLon && Lat < Lat0 + NY * DLat; }
		int CellX(double Lon) const { return std::clamp(int(std::floor((Lon - Lon0) / DLon)), 0, NX - 1); }
		int CellY(double Lat) const { return std::clamp(int(std::floor((Lat - Lat0) / DLat)), 0, NY - 1); }
		bool LandAt(int I, int J) const { return I < 0 || J < 0 || I >= NX || J >= NY || Land[size_t(J) * NX + I] != 0; }
		bool LandAtLL(double Lon, double Lat) const { return !Inside(Lon, Lat) || LandAt(CellX(Lon), CellY(Lat)); }
		FLL Centre(int I, int J) const { return { Lon0 + (I + 0.5) * DLon, Lat0 + (J + 0.5) * DLat }; }
	};

	inline double WrapLon(double Lon) { while (Lon >= 180.0) { Lon -= 360.0; } while (Lon < -180.0) { Lon += 360.0; } return Lon; }
	/** a longitude moved by whole turns to lie next to Ref (for grids that run past ±180) */
	inline double LonNear(double Lon, double Ref) { while (Lon - Ref > 180.0) { Lon -= 360.0; } while (Lon - Ref < -180.0) { Lon += 360.0; } return Lon; }

	inline double KmBetween(const FLL& A, const FLL& B)
	{
		// equirectangular: fine for the short steps of the grid and for comparing ways
		const double K = 111.195;
		const double X = (B.Lon - A.Lon) * std::cos((A.Lat + B.Lat) * 0.5 * 3.14159265358979 / 180.0);
		const double Y = B.Lat - A.Lat;
		return K * std::sqrt(X * X + Y * Y);
	}

	/** Rasterise the land polygons over [Lon0, Lon1] x [Lat0, Lat1] with NX x NY cells. */
	inline FGrid Rasterise(const FLandPolys& L, double Lon0, double Lat0, double Lon1, double Lat1, int NX, int NY)
	{
		FGrid G;
		G.Lon0 = Lon0; G.Lat0 = Lat0; G.NX = NX; G.NY = NY;
		G.DLon = (Lon1 - Lon0) / NX;
		G.DLat = (Lat1 - Lat0) / NY;
		G.Land.assign(size_t(NX) * NY, 0);
		std::vector<std::vector<double>> Cross(NY);
		for (int Wrap = -1; Wrap <= 1; ++Wrap)
		for (const FLandPolys::FPoly& Q : L.P)
		{
			// a box across the date line (lon beyond ±180) sees the land shifted by 360 degrees
			const double Off = 360.0 * Wrap;
			if (Q.MaxLon + Off < Lon0 || Q.MinLon + Off > Lon1 || Q.MaxLat < Lat0 || Q.MinLat > Lat1)
			{
				continue;
			}
			const int J0 = std::max(0, int(std::floor((Q.MinLat - Lat0) / G.DLat - 0.5)));
			const int J1 = std::min(NY - 1, int(std::ceil((Q.MaxLat - Lat0) / G.DLat - 0.5)));
			for (int J = J0; J <= J1; ++J) { Cross[J].clear(); }
			int32_t R0 = Q.FirstV;
			for (int32_t RN : Q.Rings)
			{
				for (int32_t K = 0; K < RN; ++K)
				{
					const float* A = &L.V[2 * size_t(R0 + K)];
					const float* B = &L.V[2 * size_t(R0 + (K + 1) % RN)];
					const double Ya = A[1], Yb = B[1];
					if (Ya == Yb) { continue; }
					const double YLo = std::min(Ya, Yb), YHi = std::max(Ya, Yb);
					// rows whose centre is in [YLo, YHi)
					int Ja = int(std::ceil((YLo - Lat0) / G.DLat - 0.5));
					int Jb = int(std::ceil((YHi - Lat0) / G.DLat - 0.5)) - 1;
					Ja = std::max(Ja, J0); Jb = std::min(Jb, J1);
					for (int J = Ja; J <= Jb; ++J)
					{
						const double Y = Lat0 + (J + 0.5) * G.DLat;
						const double T = (Y - Ya) / (Yb - Ya);
						Cross[J].push_back(Off + A[0] + T * (double(B[0]) - A[0]));
					}
				}
				R0 += RN;
			}
			for (int J = J0; J <= J1; ++J)
			{
				std::vector<double>& C = Cross[J];
				std::sort(C.begin(), C.end());
				for (size_t K = 0; K + 1 < C.size(); K += 2)
				{
					// cells whose centre lies in [C[K], C[K+1])
					const int I0 = std::max(0, int(std::ceil((C[K] - Lon0) / G.DLon - 0.5)));
					const int I1 = std::min(NX - 1, int(std::ceil((C[K + 1] - Lon0) / G.DLon - 0.5)) - 1);
					for (int I = I0; I <= I1; ++I) { G.Land[size_t(J) * NX + I] = 1; }
				}
			}
		}
		return G;
	}

	/** whether the straight line (on the grid) from A to B stays on water; the first SkipA and last SkipB cells of the
	 *  line are not looked at (the ship or the point close inshore, on a grid with a margin round the land) */
	inline bool ClearLine(const FGrid& G, const FLL& A, const FLL& B, double SkipA = 0.0, double SkipB = 0.0)
	{
		const double Cells = std::max(std::fabs(B.Lon - A.Lon) / G.DLon, std::fabs(B.Lat - A.Lat) / G.DLat);
		const int Steps = std::max(1, int(std::ceil(Cells * 2.0)));
		for (int K = 0; K <= Steps; ++K)
		{
			const double T = double(K) / Steps;
			if (T * Cells < SkipA || (1.0 - T) * Cells < SkipB) { continue; }
			if (G.LandAtLL(A.Lon + T * (B.Lon - A.Lon), A.Lat + T * (B.Lat - A.Lat)))
			{
				return false;
			}
		}
		return true;
	}

	/** the land grown by one cell all round: legs between waypoints keep a cell (≥ 3 km) off the coast */
	inline FGrid Dilate(const FGrid& G)
	{
		FGrid D = G;
		for (int J = 0; J < G.NY; ++J)
		{
			for (int I = 0; I < G.NX; ++I)
			{
				if (G.Land[size_t(J) * G.NX + I]) { continue; }
				bool bNear = false;
				for (int Y = J - 1; Y <= J + 1 && !bNear; ++Y)
				{
					for (int X = I - 1; X <= I + 1 && !bNear; ++X)
					{
						bNear = X >= 0 && Y >= 0 && X < G.NX && Y < G.NY && G.Land[size_t(Y) * G.NX + X];
					}
				}
				D.Land[size_t(J) * G.NX + I] = bNear ? 1 : 0;
			}
		}
		return D;
	}

	/** the nearest water cell to (I, J) within R cells (ring by ring); false if none */
	inline bool NearestWater(const FGrid& G, int& I, int& J, int R)
	{
		if (!G.LandAt(I, J)) { return true; }
		for (int D = 1; D <= R; ++D)
		{
			double Best = 1e18;
			int BI = -1, BJ = -1;
			for (int Y = J - D; Y <= J + D; ++Y)
			{
				for (int X = I - D; X <= I + D; ++X)
				{
					if (std::max(std::abs(X - I), std::abs(Y - J)) != D || G.LandAt(X, Y)) { continue; }
					const double Dd = double(X - I) * (X - I) + double(Y - J) * (Y - J);
					if (Dd < Best) { Best = Dd; BI = X; BJ = Y; }
				}
			}
			if (BI >= 0) { I = BI; J = BJ; return true; }
		}
		return false;
	}

	/** A* over the water cells, 8 ways. Out: cells from start to goal. */
	inline bool AStar(const FGrid& G, int SI, int SJ, int GI, int GJ, std::vector<std::pair<int, int>>& Out, const FGrid* Near = nullptr)
	{
		Out.clear();
		const int N = G.NX * G.NY;
		std::vector<float> Cost(N, 1e30f);
		std::vector<int32_t> From(N, -1);
		std::vector<uint8_t> Done(N, 0);
		auto Idx = [&](int I, int J) { return J * G.NX + I; };
		// step lengths in km (east-west shrinks with latitude)
		auto StepKm = [&](int J, int DI, int DJ)
		{
			const double Lat = G.Lat0 + (J + 0.5) * G.DLat;
			const double X = DI * G.DLon * std::cos(Lat * 3.14159265358979 / 180.0), Y = DJ * G.DLat;
			return 111.195 * std::sqrt(X * X + Y * Y);
		};
		auto H = [&](int I, int J) { return float(KmBetween(G.Centre(I, J), G.Centre(GI, GJ))); };
		using FNode = std::pair<float, int32_t>;
		std::priority_queue<FNode, std::vector<FNode>, std::greater<FNode>> Open;
		const int S = Idx(SI, SJ), T = Idx(GI, GJ);
		Cost[S] = 0.f;
		Open.push({ H(SI, SJ), S });
		while (!Open.empty())
		{
			const int C = Open.top().second;
			Open.pop();
			if (Done[C]) { continue; }
			Done[C] = 1;
			if (C == T) { break; }
			const int CI = C % G.NX, CJ = C / G.NX;
			for (int DJ = -1; DJ <= 1; ++DJ)
			{
				for (int DI = -1; DI <= 1; ++DI)
				{
					if (!DI && !DJ) { continue; }
					const int NI = CI + DI, NJ = CJ + DJ;
					if (G.LandAt(NI, NJ)) { continue; }
					if (DI && DJ && (G.LandAt(CI + DI, CJ) || G.LandAt(CI, CJ + DJ))) { continue; }   // no corner cutting
					const int Nn = Idx(NI, NJ);
					// water next to the land costs more: the way keeps off the coast where the sea is wide enough
					const float NC = Cost[C] + float(StepKm(CJ, DI, DJ)) * (Near && Near->LandAt(NI, NJ) ? 3.f : 1.f);
					if (NC < Cost[Nn])
					{
						Cost[Nn] = NC;
						From[Nn] = C;
						Open.push({ NC + H(NI, NJ), Nn });
					}
				}
			}
		}
		if (!Done[T]) { return false; }
		for (int C = T; C >= 0; C = From[C]) { Out.push_back({ C % G.NX, C / G.NX }); if (C == S) { break; } }
		std::reverse(Out.begin(), Out.end());
		return !Out.empty();
	}

	/** the box to plan in: around both ends with a margin, cells about CellKm (at least 3 km, at most MaxCells a side) */
	inline void PlanBox(const FLL& A, const FLL& B, double& Lon0, double& Lat0, double& Lon1, double& Lat1, int& NX, int& NY, double Grow = 1.0, int MaxCells = 360)
	{
		const double MinLon = std::min(A.Lon, B.Lon), MaxLon = std::max(A.Lon, B.Lon);
		const double MinLat = std::min(A.Lat, B.Lat), MaxLat = std::max(A.Lat, B.Lat);
		const double MidLat = (MinLat + MaxLat) * 0.5;
		const double CosL = std::max(0.2, std::cos(MidLat * 3.14159265358979 / 180.0));
		// margin: 40 % of the size plus 0.6 deg (≈ 65 km), so the way may swing round a cape or an island
		const double MLon = ((MaxLon - MinLon) * 0.4 + 0.6 / CosL) * Grow, MLat = ((MaxLat - MinLat) * 0.4 + 0.6) * Grow;
		Lon0 = MinLon - MLon; Lon1 = MaxLon + MLon;
		Lat0 = std::max(-84.0, MinLat - MLat); Lat1 = std::min(84.0, MaxLat + MLat);
		const double WKm = (Lon1 - Lon0) * 111.195 * CosL, HKm = (Lat1 - Lat0) * 111.195;
		const double CellKm = std::max(3.0, std::max(WKm, HKm) / MaxCells);
		NX = std::max(8, std::min(MaxCells, int(std::ceil(WKm / CellKm))));
		NY = std::max(8, std::min(MaxCells, int(std::ceil(HKm / CellKm))));
	}

	enum class EPathResult { Direct, AroundLand, MarkOnLand, NoWay };

	/**
	 * Plan a way by sea from From to To on the grid G (G must cover both). Out: waypoints after From, the last one To
	 * (or the water next to it when To is on land: OutTo). Legs longer than MaxLegKm are cut.
	 */
	inline EPathResult PlanOnGrid(const FGrid& G, const FLL& From, const FLL& To, std::vector<FLL>& Out, FLL& OutTo, double MaxLegKm = 150.0)
	{
		Out.clear();
		OutTo = To;
		int SI = G.CellX(From.Lon), SJ = G.CellY(From.Lat), GI = G.CellX(To.Lon), GJ = G.CellY(To.Lat);
		const bool bMarkLand = G.LandAt(GI, GJ);
		if (bMarkLand)
		{
			if (!NearestWater(G, GI, GJ, std::max(G.NX, G.NY))) { return EPathResult::NoWay; }
			OutTo = G.Centre(GI, GJ);
		}
		// the ship by the shore (the 1:50m coast is a few km off): start from the nearest water cell
		const bool bStartLand = G.LandAt(SI, SJ);
		if (bStartLand && !NearestWater(G, SI, SJ, 8)) { return EPathResult::NoWay; }
		std::vector<FLL> Pts;
		EPathResult Res = bMarkLand ? EPathResult::MarkOnLand : EPathResult::Direct;
		const FLL S0 = bStartLand ? G.Centre(SI, SJ) : From;
		const FGrid D = Dilate(G);
		const double Skip = 1.5;   // cells: the ends may lie close inshore
		if (ClearLine(D, S0, OutTo, Skip, Skip))
		{
			if (bStartLand) { Pts.push_back(S0); }
			Pts.push_back(OutTo);
		}
		else
		{
			std::vector<std::pair<int, int>> Cells;
			if (!AStar(G, SI, SJ, GI, GJ, Cells, &D)) { return EPathResult::NoWay; }
			if (!bMarkLand) { Res = EPathResult::AroundLand; }
			// pull straight: from each kept point, go to the farthest cell still in clear sight
			std::vector<FLL> C;
			C.reserve(Cells.size());
			for (const auto& Ce : Cells) { C.push_back(G.Centre(Ce.first, Ce.second)); }
			C.back() = OutTo;
			FLL At = S0;
			if (bStartLand) { Pts.push_back(S0); }
			size_t K = 0;
			while (K + 1 < C.size())
			{
				size_t Far = K + 1;
				for (size_t L = C.size() - 1; L > K + 1; --L)
				{
					// clear of the land with a cell to spare (the ends excepted); in a narrow passage, clear at all
					if (ClearLine(D, At, C[L], K == 0 ? Skip : 0.0, L + 1 == C.size() ? Skip : 0.0)) { Far = L; break; }
				}
				if (Far == K + 1)
				{
					for (size_t L = C.size() - 1; L > K + 1; --L)
					{
						if (ClearLine(G, At, C[L])) { Far = L; break; }
					}
				}
				Pts.push_back(C[Far]);
				At = C[Far];
				K = Far;
			}
			if (Pts.empty() || KmBetween(Pts.back(), OutTo) > 1e-6) { Pts.push_back(OutTo); }
		}
		// cut long legs (a great circle leaves the straight lon/lat line on long legs)
		FLL Prev = From;
		for (const FLL& P : Pts)
		{
			const double Km = KmBetween(Prev, P);
			const int Pieces = std::max(1, int(std::ceil(Km / MaxLegKm)));
			for (int K = 1; K <= Pieces; ++K)
			{
				const double T = double(K) / Pieces;
				Out.push_back({ Prev.Lon + T * (P.Lon - Prev.Lon), Prev.Lat + T * (P.Lat - Prev.Lat) });
			}
			Prev = P;
		}
		return Res;
	}

	/** the whole job: box, grid and way (OutGrid kept to check the way later as the ship sails) */
	inline EPathResult PlanSeaPath(const FLandPolys& L, const FLL& From, const FLL& To, std::vector<FLL>& Out, FLL& OutTo, FGrid& OutGrid)
	{
		// across the date line: the point's longitude is taken next to the ship's (the grid may run past ±180)
		FLL T = To;
		while (T.Lon - From.Lon > 180.0) { T.Lon -= 360.0; }
		while (T.Lon - From.Lon < -180.0) { T.Lon += 360.0; }
		// no way inside the box (a long peninsula, a closed bay): look again over a wider box
		EPathResult R = EPathResult::NoWay;
		for (const double Grow : { 1.0, 4.0, 12.0 })
		{
			double Lon0, Lat0, Lon1, Lat1;
			int NX, NY;
			PlanBox(From, T, Lon0, Lat0, Lon1, Lat1, NX, NY, Grow);
			OutGrid = Rasterise(L, Lon0, Lat0, Lon1, Lat1, NX, NY);
			R = PlanOnGrid(OutGrid, From, T, Out, OutTo);
			if (R != EPathResult::NoWay)
			{
				break;
			}
		}
		for (FLL& P : Out) { P.Lon = WrapLon(P.Lon); }
		OutTo.Lon = WrapLon(OutTo.Lon);
		return R;
	}
}
