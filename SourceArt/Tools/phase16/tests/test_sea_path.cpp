// Unit tests for SeaPathMath.h (v0.31.1: the way to the set point keeps off the land). Run: SourceArt\Tools\run_unit_tests.bat
#include "SeaPathMath.h"
#include <cstdio>

using namespace SeaPathMath;
static int Fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++Fails; } } while (0)

// a square island [x0,x1] x [y0,y1] (optionally with a square lake inside)
static void AddBox(FLandPolys& L, float X0, float Y0, float X1, float Y1, bool bLake = false)
{
	FLandPolys::FPoly Q{ X0, Y0, X1, Y1, int32_t(L.V.size() / 2), {} };
	const float R[] = { X0, Y0, X1, Y0, X1, Y1, X0, Y1 };
	L.V.insert(L.V.end(), R, R + 8);
	Q.Rings.push_back(4);
	if (bLake)
	{
		const float Mx = (X0 + X1) * 0.5f, My = (Y0 + Y1) * 0.5f, H = (X1 - X0) * 0.2f;
		const float K[] = { Mx - H, My - H, Mx + H, My - H, Mx + H, My + H, Mx - H, My + H };
		L.V.insert(L.V.end(), K, K + 8);
		Q.Rings.push_back(4);
	}
	L.P.push_back(Q);
}

static bool PathOnWater(const FGrid& G, const FLL& From, const std::vector<FLL>& P)
{
	FLL A = From;
	for (const FLL& B : P)
	{
		if (!ClearLine(G, A, B)) { return false; }
		A = B;
	}
	return true;
}

int main()
{
	// an island 1 x 2 degrees in the middle, a lake in it
	FLandPolys L;
	AddBox(L, 140.0f, 30.0f, 141.0f, 32.0f, true);
	{
		FGrid G = Rasterise(L, 138.0, 29.0, 143.0, 33.0, 100, 80);
		CHECK(G.LandAtLL(140.2, 30.2) && G.LandAtLL(140.8, 31.8));
		CHECK(!G.LandAtLL(139.5, 31.0) && !G.LandAtLL(141.5, 31.0));
		CHECK(!G.LandAtLL(140.5, 31.0));   // the lake is water
		CHECK(!ClearLine(G, { 139.0, 31.0 }, { 142.0, 31.0 }) && ClearLine(G, { 139.0, 29.5 }, { 142.0, 29.5 }));
	}
	// open water: straight
	{
		std::vector<FLL> P; FLL To; FGrid G;
		CHECK(PlanSeaPath(L, { 138.5, 29.5 }, { 142.5, 29.5 }, P, To, G) == EPathResult::Direct && P.size() >= 1);
		CHECK(std::fabs(P.back().Lon - 142.5) < 1e-9);
	}
	// the island in the way: around it, every leg on water, not too long
	{
		std::vector<FLL> P; FLL To; FGrid G;
		const FLL From{ 139.0, 31.0 }, Mark{ 142.0, 31.0 };
		CHECK(PlanSeaPath(L, From, Mark, P, To, G) == EPathResult::AroundLand);
		CHECK(P.size() >= 2 && PathOnWater(G, From, P));
		double Km = 0; FLL A = From;
		for (const FLL& B : P) { Km += KmBetween(A, B); A = B; }
		std::printf("around the island: %zu waypoints, %.0f km (straight %.0f km)\n", P.size(), Km, KmBetween(From, Mark));
		CHECK(Km < KmBetween(From, Mark) * 1.6 && std::fabs(P.back().Lon - 142.0) < 1e-9);
	}
	// the mark on land: the way ends on the water next to it
	{
		std::vector<FLL> P; FLL To; FGrid G;
		CHECK(PlanSeaPath(L, { 139.0, 31.0 }, { 140.1, 31.0 }, P, To, G) == EPathResult::MarkOnLand);
		CHECK(!G.LandAtLL(To.Lon, To.Lat) && KmBetween(To, { 140.0, 31.0 }) < 15.0);
	}
	// a long wall (a peninsula from the south edge): the way goes round its tip
	{
		FLandPolys W;
		AddBox(W, 140.0f, 20.0f, 140.5f, 35.0f);
		std::vector<FLL> P; FLL To; FGrid G;
		const FLL From{ 139.0, 30.0 }, Mark{ 141.5, 30.0 };
		CHECK(PlanSeaPath(W, From, Mark, P, To, G) == EPathResult::AroundLand && PathOnWater(G, From, P));
		std::printf("round the peninsula: %zu waypoints, grid %d x %d\n", P.size(), G.NX, G.NY);
		double MaxLat = 0; for (const FLL& B : P) { MaxLat = std::max(MaxLat, B.Lat); }
		CHECK(MaxLat > 35.0);
	}
	// a narrow strait (about 1.5 cells, closed by the margin of a cell): the way still goes through it
	{
		FLandPolys W;
		AddBox(W, 140.0f, 20.0f, 140.5f, 30.97f);
		AddBox(W, 140.0f, 31.03f, 140.5f, 42.0f);
		std::vector<FLL> P; FLL To; FGrid G;
		const FLL From{ 139.0, 31.0 }, Mark{ 141.5, 31.0 };
		const EPathResult R = PlanSeaPath(W, From, Mark, P, To, G);
		double Km = 0; FLL A = From;
		for (const FLL& B : P) { Km += KmBetween(A, B); A = B; }
		std::printf("through the strait: %zu waypoints, %.0f km, cell %.1f km\n", P.size(), Km, G.DLat * 111.2);
		CHECK(R != EPathResult::NoWay && PathOnWater(G, From, P) && Km < 400.0);
	}
	{
		FLandPolys W;
		AddBox(W, 140.0f, 20.0f, 140.5f, 30.97f);
		AddBox(W, 140.0f, 31.03f, 140.5f, 42.0f);
		std::vector<FLL> P; FLL To; FGrid G;
		const FLL From{ 139.0, 32.0 }, Mark{ 141.5, 30.0 };
		const EPathResult R = PlanSeaPath(W, From, Mark, P, To, G);
		double Km = 0; FLL A = From;
		for (const FLL& B : P) { Km += KmBetween(A, B); A = B; }
		std::printf("into the strait: %zu waypoints, %.0f km\n", P.size(), Km);
		CHECK(R == EPathResult::AroundLand && PathOnWater(G, From, P) && Km < 450.0);
	}
	// across the date line: an island at 179.5..180, the way from 178 E to 178 W
	{
		FLandPolys D;
		AddBox(D, 179.0f, -1.0f, 180.0f, 1.0f);
		std::vector<FLL> P; FLL To; FGrid G;
		const EPathResult R = PlanSeaPath(D, { 178.0, 0.0 }, { -178.0, 0.0 }, P, To, G);
		CHECK(R == EPathResult::AroundLand && !P.empty() && std::fabs(P.back().Lon + 178.0) < 1e-9);
		for (const FLL& B : P) { CHECK(B.Lon >= -180.0 && B.Lon < 180.0); }
	}
	// the ship just inside the 1:50m coast: starts from the water next to it
	{
		std::vector<FLL> P; FLL To; FGrid G;
		const EPathResult R = PlanSeaPath(L, { 140.98, 31.0 }, { 142.0, 31.0 }, P, To, G);
		CHECK(R == EPathResult::Direct && P.size() >= 2);
	}
	std::printf("%s (%d failures)\n", Fails ? "FAILED" : "all passed", Fails);
	return Fails ? 1 : 0;
}
