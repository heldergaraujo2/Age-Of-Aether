#include "World/AoaWorldMacroNavLibrary.h"
#include "Algo/Reverse.h"
#include <queue>
#include <vector>
#include <functional>

namespace
{
#include "AoaMacroNavData.inl"

	FORCEINLINE int32 CellIndex(int32 X, int32 Y) { return Y * UAoaWorldMacroNavLibrary::GridSize + X; }

	FORCEINLINE bool WordBit(int32 X, int32 Y)
	{
		const int32 Word = Y * 4 + (X >> 6);
		const int32 Bit = X & 63;
		return ((GAoaMacroNavWords[Word] >> Bit) & 1ULL) != 0ULL;
	}

	FVector2D CellCenter(int32 X, int32 Y)
	{
		return FVector2D((X + 0.5f) * UAoaWorldMacroNavLibrary::CellSizeCm, (Y + 0.5f) * UAoaWorldMacroNavLibrary::CellSizeCm);
	}

	bool NearestWalkable(int32 InX, int32 InY, int32& OutX, int32& OutY)
	{
		const int32 N = UAoaWorldMacroNavLibrary::GridSize;
		InX = FMath::Clamp(InX, 0, N - 1);
		InY = FMath::Clamp(InY, 0, N - 1);
		if (UAoaWorldMacroNavLibrary::IsWalkableCell(InX, InY)) { OutX = InX; OutY = InY; return true; }
		for (int32 R = 1; R <= 16; ++R)
		{
			bool bFound = false;
			float BestD = TNumericLimits<float>::Max();
			int32 BX = InX, BY = InY;
			for (int32 dy = -R; dy <= R; ++dy)
			{
				for (int32 dx = -R; dx <= R; ++dx)
				{
					if (FMath::Max(FMath::Abs(dx), FMath::Abs(dy)) != R) { continue; }
					const int32 X = InX + dx, Y = InY + dy;
					if (X < 0 || Y < 0 || X >= N || Y >= N) { continue; }
					if (!UAoaWorldMacroNavLibrary::IsWalkableCell(X, Y)) { continue; }
					const float D = static_cast<float>(dx * dx + dy * dy);
					if (D < BestD) { BestD = D; BX = X; BY = Y; bFound = true; }
				}
			}
			if (bFound) { OutX = BX; OutY = BY; return true; }
		}
		return false;
	}
}

bool UAoaWorldMacroNavLibrary::IsWalkableCell(int32 X, int32 Y)
{
	if (X < 0 || Y < 0 || X >= GridSize || Y >= GridSize) { return false; }
	return WordBit(X, Y);
}

bool UAoaWorldMacroNavLibrary::IsWalkablePosition(const FVector& WorldPosition)
{
	const int32 X = FMath::Clamp(FMath::FloorToInt(static_cast<float>(WorldPosition.X) / CellSizeCm), 0, GridSize - 1);
	const int32 Y = FMath::Clamp(FMath::FloorToInt(static_cast<float>(WorldPosition.Y) / CellSizeCm), 0, GridSize - 1);
	return IsWalkableCell(X, Y);
}

bool UAoaWorldMacroNavLibrary::SegmentWalkable(const FVector& A, const FVector& B)
{
	const double Dx = B.X - A.X, Dy = B.Y - A.Y;
	const double Len = FMath::Sqrt(Dx * Dx + Dy * Dy);
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(static_cast<float>(Len / 1200.0)));
	for (int32 i = 0; i <= Steps; ++i)
	{
		const double T = static_cast<double>(i) / static_cast<double>(Steps);
		const FVector P(A.X + Dx * T, A.Y + Dy * T, 0.0);
		if (!IsWalkablePosition(P)) { return false; }
	}
	return true;
}

bool UAoaWorldMacroNavLibrary::FindMacroPath(const FVector& From, const FVector& To, TArray<FVector>& OutPoints)
{
	OutPoints.Reset();
	const int32 N = GridSize;
	const int32 SX = FMath::Clamp(FMath::FloorToInt(static_cast<float>(From.X) / CellSizeCm), 0, N - 1);
	const int32 SY = FMath::Clamp(FMath::FloorToInt(static_cast<float>(From.Y) / CellSizeCm), 0, N - 1);
	const int32 TX = FMath::Clamp(FMath::FloorToInt(static_cast<float>(To.X) / CellSizeCm), 0, N - 1);
	const int32 TY = FMath::Clamp(FMath::FloorToInt(static_cast<float>(To.Y) / CellSizeCm), 0, N - 1);
	int32 SXW, SYW, TXW, TYW;
	if (!NearestWalkable(SX, SY, SXW, SYW) || !NearestWalkable(TX, TY, TXW, TYW)) { return false; }

	TArray<FVector> Cells;
	if (SXW == TXW && SYW == TYW)
	{
		Cells.Add(From);
		Cells.Add(To);
		OutPoints = Cells;
		return true;
	}
	// Linha de visada direta: nao precisa de A*.
	if (SegmentWalkable(From, To))
	{
		OutPoints.Add(From);
		OutPoints.Add(To);
		return true;
	}

	const int32 Total = N * N;
	TArray<float> GScore; GScore.Init(TNumericLimits<float>::Max(), Total);
	TArray<int32> Parent; Parent.Init(-1, Total);
	struct FNode { float F; int32 Idx; bool operator>(const FNode& O) const { return F > O.F; } };
	std::priority_queue<FNode, std::vector<FNode>, std::greater<FNode>> Open;
	const int32 StartIdx = CellIndex(SXW, SYW);
	const int32 GoalIdx = CellIndex(TXW, TYW);
	GScore[StartIdx] = 0.f;
	Open.push({ static_cast<float>(FVector2D::Distance(FVector2D(SXW, SYW), FVector2D(TXW, TYW))), StartIdx });

	static const int32 DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int32 DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	bool bFound = false;
	while (!Open.empty())
	{
		const FNode Cur = Open.top(); Open.pop();
		if (Cur.Idx == GoalIdx) { bFound = true; break; }
		const int32 CX = Cur.Idx % N, CY = Cur.Idx / N;
		const float CurG = GScore[Cur.Idx];
		for (int32 d = 0; d < 8; ++d)
		{
			const int32 NX = CX + DX[d], NY = CY + DY[d];
			if (NX < 0 || NY < 0 || NX >= N || NY >= N || !IsWalkableCell(NX, NY)) { continue; }
			if (d >= 4 && (!IsWalkableCell(CX + DX[d], CY) || !IsWalkableCell(CX, CY + DY[d]))) { continue; }
			const float Step = (d >= 4) ? 1.41421356f : 1.0f;
			const float NG = CurG + Step;
			const int32 NIdx = CellIndex(NX, NY);
			if (NG + 0.0001f < GScore[NIdx])
			{
				GScore[NIdx] = NG;
				Parent[NIdx] = Cur.Idx;
				const float H = static_cast<float>(FVector2D::Distance(FVector2D(NX, NY), FVector2D(TXW, TYW)));
				Open.push({ NG + H, NIdx });
			}
		}
	}
	if (!bFound) { return false; }

	TArray<FVector2D> Raw;
	for (int32 Idx = GoalIdx; Idx != -1; Idx = Parent[Idx])
	{
		Raw.Add(CellCenter(Idx % N, Idx / N));
		if (Idx == StartIdx) { break; }
	}
	Algo::Reverse(Raw);

	// Suavizacao gulosa por linha de visada (waypoints minimos).
	OutPoints.Add(From);
	FVector CurPos = From;
	int32 i = 0;
	while (i < Raw.Num() - 1)
	{
		int32 BestJ = i + 1;
		for (int32 j = Raw.Num() - 1; j > i; --j)
		{
			const FVector Cand(Raw[j].X, Raw[j].Y, From.Z);
			if (SegmentWalkable(CurPos, Cand)) { BestJ = j; break; }
		}
		const FVector Next(Raw[BestJ].X, Raw[BestJ].Y, From.Z);
		if (FVector::Dist2D(Next, OutPoints.Last()) > 100.0)
		{
			OutPoints.Add(Next);
		}
		CurPos = Next;
		i = BestJ;
	}
	if (FVector::Dist2D(To, OutPoints.Last()) > 100.0) { OutPoints.Add(To); }
	else { OutPoints.Last() = To; }
	return OutPoints.Num() >= 2;
}

int32 UAoaWorldMacroNavLibrary::CountWalkableCells()
{
	int32 Count = 0;
	for (int32 Y = 0; Y < GridSize; ++Y)
	{
		for (int32 X = 0; X < GridSize; ++X)
		{
			if (IsWalkableCell(X, Y)) { ++Count; }
		}
	}
	return Count;
}

FString UAoaWorldMacroNavLibrary::DescribeMacroNav()
{
	return FString::Printf(TEXT("MacroNav 200x200 (50 m/celula, 10x10 km): %d/%d celulas caminhaveis (rios/agua bloqueados; 26 nucleos caminhaveis); A* 8 direcoes + suavizacao por linha de visada"),
		CountWalkableCells(), GridSize * GridSize);
}
