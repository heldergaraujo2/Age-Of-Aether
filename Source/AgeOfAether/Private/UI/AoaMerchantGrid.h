#pragma once

namespace AoaMerchantGrid
{
	struct Page
	{
		unsigned char Rows[8] = {};
		bool Place(int Width, int Height, int& X, int& Y)
		{
			if (Width < 1 || Width > 8 || Height < 1 || Height > 8) { return false; }
			for (int Row = 0; Row <= 8 - Height; ++Row)
			{
				for (int Col = 0; Col <= 8 - Width; ++Col)
				{
					const unsigned Mask = ((1u << Width) - 1u) << Col;
					bool Free = true;
					for (int I = Row; I < Row + Height; ++I)
					{
						if (Rows[I] & Mask) { Free = false; break; }
					}
					if (!Free) { continue; }
					for (int I = Row; I < Row + Height; ++I) { Rows[I] |= static_cast<unsigned char>(Mask); }
					X = Col;
					Y = Row;
					return true;
				}
			}
			return false;
		}
	};
}
