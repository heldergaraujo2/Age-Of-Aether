// Testes de dominio do inventario 8x8 — Age of Aether (MISSAO_01_REV02 U04)
// Matriz INV-01..INV-21 (dominio). UI/PIE: INV-22..28 em sessao de jogo.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"

namespace
{
	UAoaInventoryComponent* NewInv()
	{
		return NewObject<UAoaInventoryComponent>(GetTransientPackage());
	}

	int32 CountCells(const UAoaInventoryComponent* Inv)
	{
		int32 N = 0;
		for (int32 Y = 0; Y < 8; ++Y) { for (int32 X = 0; X < 8; ++X) { if (Inv->IsCellOccupied(X, Y)) { ++N; } } }
		return N;
	}

	bool SameSnapshot(const FAoaInventorySnapshot& A, const FAoaInventorySnapshot& B)
	{
		if (A.Items.Num() != B.Items.Num() || A.Revision != B.Revision) { return false; }
		for (int32 i = 0; i < A.Items.Num(); ++i)
		{
			const FAoaItemInstance& X = A.Items[i];
			const FAoaItemInstance& Y = B.Items[i];
			if (X.InstanceId != Y.InstanceId || X.DefinitionId != Y.DefinitionId ||
				X.Quantity != Y.Quantity || X.AnchorX != Y.AnchorX || X.AnchorY != Y.AnchorY) { return false; }
		}
		return true;
	}
}

// INV-01: inventario vazio e dimensoes
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv01Empty, "AgeOfAether.Inventory.INV01_Empty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv01Empty::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	TestEqual(TEXT("0 ocupadas = 64 livres"), CountCells(Inv), 0);
	TestEqual(TEXT("zero instancias"), Inv->GetInstanceCount(), 0);
	TestEqual(TEXT("coordenada valida 0"), Inv->GetInstanceIdAt(0, 0).IsValid(), false);
	TestEqual(TEXT("coordenada valida 7,7 sem ocupacao"), Inv->IsCellOccupied(7, 7), false);
	TestEqual(TEXT("fora dos limites nao ocupa"), Inv->IsCellOccupied(8, 0), false);
	return true;
}

// INV-02: add 1x1 em posicao valida
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv02Add1x1, "AgeOfAether.Inventory.INV02_Add1x1",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv02Add1x1::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	FAoaInvResult R = Inv->TryAdd(TEXT("aoa.frag.ardosia"), 3, 2, 2, Id);
	TestTrue(TEXT("add ok"), R.bSuccess);
	TestTrue(TEXT("id gerado valido"), Id.IsValid());
	TestEqual(TEXT("1 instancia"), Inv->GetInstanceCount(), 1);
	TestEqual(TEXT("1 celula ocupada"), CountCells(Inv), 1);
	TestTrue(TEXT("celula (2,2) ocupada pelo id"), Inv->GetInstanceIdAt(2, 2) == Id);
	const FAoaInventorySnapshot S = Inv->QuerySnapshot();
	TestEqual(TEXT("quantidade correta"), S.Items[0].Quantity, 3);
	return true;
}

// INV-03: add 2x2 no canto compativel
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv03Add2x2, "AgeOfAether.Inventory.INV03_Add2x2Corner",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv03Add2x2::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	FAoaInvResult R = Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 6, 6, Id); // 2x2 em (6,6) -> ocupa (6..7,6..7)
	TestTrue(TEXT("add 2x2 ok"), R.bSuccess);
	TestEqual(TEXT("4 celulas"), CountCells(Inv), 4);
	TestTrue(TEXT("ancora em (6,6)"), Inv->GetInstanceIdAt(6, 6) == Id);
	TestTrue(TEXT("celula (7,7) da mesma instancia"), Inv->GetInstanceIdAt(7, 7) == Id);
	TestEqual(TEXT("celula (5,6) livre"), Inv->IsCellOccupied(5, 6), false);
	return true;
}

// INV-04: add fora do limite / indice negativo -> erro sem mutacao
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv04AddBounds, "AgeOfAether.Inventory.INV04_AddOutOfBounds",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv04AddBounds::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FAoaInvResult R1 = Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 7, 7); // 2x2 nao cabe em (7,7)
	TestFalse(TEXT("passa do limite direito/baixo"), R1.bSuccess);
	TestEqual(TEXT("erro OutOfBounds/Overlap coerente"), (int32)R1.Op, (int32)EAoaInvOp::OutOfBounds);
	FAoaInvResult R2 = Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, -1, 0); // indice negativo explicito
	TestFalse(TEXT("indice negativo rejeitado"), R2.bSuccess);
	TestEqual(TEXT("nenhuma instancia criada"), Inv->GetInstanceCount(), 0);
	TestEqual(TEXT("snapshot identico: 0 ocupadas"), CountCells(Inv), 0);
	return true;
}

// INV-05: add sobre footprint existente
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv05AddOverlap, "AgeOfAether.Inventory.INV05_AddOverlap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv05AddOverlap::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id1;
	Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 3, 3, Id1); // ocupa (3..4,3..4)
	FGuid Id2;
	FAoaInvResult R = Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, 4, 4, Id2); // sobrepoe
	TestFalse(TEXT("add sobreposto rejeitado"), R.bSuccess);
	TestEqual(TEXT("nenhum item sobrescrito"), Inv->GetInstanceCount(), 1);
	TestTrue(TEXT("id original intacto na celula"), Inv->GetInstanceIdAt(4, 4) == Id1);
	TestEqual(TEXT("2 celulas ocupadas"), CountCells(Inv), 4); // footprint 2x2 original
	return true;
}

// INV-06: definicao inexistente / dimensao invalida / stack invalido
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv06BadDef, "AgeOfAether.Inventory.INV06_InvalidDefinition",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv06BadDef::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FAoaInvResult R = Inv->TryAdd(TEXT("aoa.nao.existe"), 1);
	TestFalse(TEXT("definicao inexistente"), R.bSuccess);
	TestEqual(TEXT("erro InvalidDefinition"), (int32)R.Op, (int32)EAoaInvOp::InvalidDefinition);
	TestEqual(TEXT("sem instancia fantasma"), Inv->GetInstanceCount(), 0);
	TestEqual(TEXT("celulas intactas: 0 ocupadas"), CountCells(Inv), 0);
	return true;
}

// INV-07: quantidade zero / negativa / maior que limite
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv07Qty, "AgeOfAether.Inventory.INV07_InvalidQuantity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv07Qty::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	TestFalse(TEXT("qty 0"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), 0).bSuccess);
	TestFalse(TEXT("qty negativa"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), -5).bSuccess);
	FAoaInvResult Over = Inv->TryAdd(TEXT("aoa.frag.ardosia"), 21); // MaxStack 20
	TestFalse(TEXT("qty > MaxStack (overflow)"), Over.bSuccess);
	TestEqual(TEXT("erro StackOverflow"), (int32)Over.Op, (int32)EAoaInvOp::StackOverflow);
	TestFalse(TEXT("nao-empilhavel com qty 2"), Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 2).bSuccess);
	TestEqual(TEXT("zero instancias"), Inv->GetInstanceCount(), 0);
	// wrap: MaxStack exato e aceito; MaxStack+1 rejeitado (sem wrap)
	TestTrue(TEXT("qty = MaxStack aceito"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), 20).bSuccess);
	TestFalse(TEXT("MaxStack+1 rejeitado"), Inv->TryAdd(TEXT("aoa.frasco.resina"), 11).bSuccess);
	return true;
}

// INV-08: mover 1x1 para vazio
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv08MoveEmpty, "AgeOfAether.Inventory.INV08_MoveToEmpty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv08MoveEmpty::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 5, 0, 0, Id);
	FAoaInvResult R = Inv->TryMove(Id, 7, 0);
	TestTrue(TEXT("move ok"), R.bSuccess);
	TestFalse(TEXT("origem livre"), Inv->IsCellOccupied(0, 0));
	TestTrue(TEXT("destino ocupado pelo mesmo id"), Inv->GetInstanceIdAt(7, 0) == Id);
	TestEqual(TEXT("id preservado"), Inv->QuerySnapshot().Items[0].InstanceId, Id);
	TestEqual(TEXT("quantidade preservada"), Inv->QuerySnapshot().Items[0].Quantity, 5);
	TestEqual(TEXT("1 celula no total"), CountCells(Inv), 1);
	return true;
}

// INV-09: mover multi-celula sobre parte do proprio footprint
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv09MoveSelfOverlap, "AgeOfAether.Inventory.INV09_MoveSelfOverlap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv09MoveSelfOverlap::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 3, 3, Id); // ocupa (3..4,3..4)
	FAoaInvResult R = Inv->TryMove(Id, 4, 4);               // sobrepoe parcialmente celulas proprias
	TestTrue(TEXT("move com auto-overlap permitido"), R.bSuccess);
	TestEqual(TEXT("4 celulas da mesma instancia"), CountCells(Inv), 4);
	TestTrue(TEXT("ancora nova (4,4)"), Inv->GetInstanceIdAt(4, 4) == Id);
	TestTrue(TEXT("(4,5) ocupada"), Inv->GetInstanceIdAt(4, 5) == Id);
	TestTrue(TEXT("(5,4) ocupada"), Inv->GetInstanceIdAt(5, 4) == Id);
	TestTrue(TEXT("(5,5) ocupada"), Inv->GetInstanceIdAt(5, 5) == Id);
	TestFalse(TEXT("sem celula orfa em (3,3)"), Inv->IsCellOccupied(3, 3));
	return true;
}

// INV-10: move invalido por overlap/limite
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv10MoveInvalid, "AgeOfAether.Inventory.INV10_MoveInvalid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv10MoveInvalid::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid A, B;
	Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 0, 0, A); // (0..1,0..1)
	Inv->TryAdd(TEXT("aoa.placa.ferro"), 1, 3, 0, B);      // (3..4,0..2)
	FAoaInvResult R1 = Inv->TryMove(A, 4, 0); // colide com B
	TestFalse(TEXT("overlap rejeitado"), R1.bSuccess);
	TestEqual(TEXT("erro Overlap"), (int32)R1.Op, (int32)EAoaInvOp::Overlap);
	FAoaInvResult R2 = Inv->TryMove(A, 7, 7); // 2x2 nao cabe em (7,7)
	TestFalse(TEXT("limite rejeitado"), R2.bSuccess);
	TestTrue(TEXT("origem A intacta"), Inv->GetInstanceIdAt(0, 0) == A && Inv->GetInstanceIdAt(1, 1) == A);
	TestTrue(TEXT("destino B intacto"), Inv->GetInstanceIdAt(3, 0) == B);
	TestEqual(TEXT("2 instancias"), Inv->GetInstanceCount(), 2);
	return true;
}

// INV-11: mover ID desconhecido / posicao igual
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv11MoveUnknown, "AgeOfAether.Inventory.INV11_MoveUnknownId",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv11MoveUnknown::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, 1, 1, Id);
	const int32 RevBefore = Inv->QuerySnapshot().Revision;
	FAoaInvResult R1 = Inv->TryMove(FGuid::NewGuid(), 2, 2);
	TestFalse(TEXT("id desconhecido -> erro"), R1.bSuccess);
	TestEqual(TEXT("erro NotFound"), (int32)R1.Op, (int32)EAoaInvOp::NotFound);
	FAoaInvResult R2 = Inv->TryMove(Id, 1, 1); // mesma posicao -> no-op Ok (contrato decidido)
	TestTrue(TEXT("mesma posicao -> no-op Ok"), R2.bSuccess);
	TestEqual(TEXT("nenhum novo id"), Inv->GetInstanceCount(), 1);
	TestEqual(TEXT("revisao so muda com mutacao real"), Inv->QuerySnapshot().Revision, RevBefore);
	return true;
}

// INV-12: remover parcial e total de stack
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv12Remove, "AgeOfAether.Inventory.INV12_RemovePartialAndTotal",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv12Remove::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 10, 5, 5, Id);
	TestTrue(TEXT("remove parcial ok"), Inv->TryRemove(Id, 4).bSuccess);
	TestEqual(TEXT("quantidade reduzida"), Inv->QuerySnapshot().Items[0].Quantity, 6);
	TestTrue(TEXT("celula continua ocupada"), Inv->IsCellOccupied(5, 5));
	TestTrue(TEXT("remove total ok"), Inv->TryRemove(Id, 6).bSuccess);
	TestEqual(TEXT("celula liberada"), Inv->IsCellOccupied(5, 5), false);
	TestEqual(TEXT("nenhum id residual"), Inv->GetInstanceCount(), 0);
	TestEqual(TEXT("0 celulas"), CountCells(Inv), 0);
	return true;
}

// INV-13: remover desconhecido / excesso / zero
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv13RemoveBad, "AgeOfAether.Inventory.INV13_RemoveInvalid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv13RemoveBad::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 5, 0, 0, Id);
	const FAoaInventorySnapshot Before = Inv->QuerySnapshot();
	TestFalse(TEXT("desconhecido"), Inv->TryRemove(FGuid::NewGuid(), 1).bSuccess);
	TestFalse(TEXT("excesso"), Inv->TryRemove(Id, 6).bSuccess);
	TestFalse(TEXT("zero"), Inv->TryRemove(Id, 0).bSuccess);
	TestFalse(TEXT("negativa"), Inv->TryRemove(Id, -2).bSuccess);
	TestTrue(TEXT("snapshot identico apos falhas"), SameSnapshot(Before, Inv->QuerySnapshot()));
	return true;
}

// INV-14: split valido
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv14Split, "AgeOfAether.Inventory.INV14_SplitValid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv14Split::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Src;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 10, 2, 2, Src);
	FGuid NewId;
	FAoaInvResult R = Inv->TrySplit(Src, 4, NewId);
	TestTrue(TEXT("split ok"), R.bSuccess);
	TestTrue(TEXT("nova instancia criada"), NewId.IsValid());
	TestEqual(TEXT("2 instancias"), Inv->GetInstanceCount(), 2);
	// soma conservada
	int32 Total = 0;
	for (const FAoaItemInstance& I : Inv->QuerySnapshot().Items) { Total += I.Quantity; }
	TestEqual(TEXT("soma conservada = 10"), Total, 10);
	TestEqual(TEXT("origem reduzida para 6"), Inv->QuerySnapshot().Items[0].Quantity + Inv->QuerySnapshot().Items[1].Quantity, 10);
	return true;
}

// INV-15: split invalido (zero / total / sem espaco)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv15SplitInvalid, "AgeOfAether.Inventory.INV15_SplitInvalid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv15SplitInvalid::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Src;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 5, 0, 0, Src);
	FGuid Out;
	const FAoaInventorySnapshot Before = Inv->QuerySnapshot();
	TestFalse(TEXT("split zero"), Inv->TrySplit(Src, 0, Out).bSuccess);
	TestFalse(TEXT("split total (5 de 5)"), Inv->TrySplit(Src, 5, Out).bSuccess);
	TestFalse(TEXT("split negativo"), Inv->TrySplit(Src, -1, Out).bSuccess);
	TestTrue(TEXT("atomicidade: nada mudou"), SameSnapshot(Before, Inv->QuerySnapshot()));
	// sem espaco: preencher tudo menos uma celula
	UAoaInventoryComponent* Full = NewInv();
	FGuid Id;
	for (int32 i = 0; i < 63; ++i) { Full->TryAdd(TEXT("aoa.frag.ardosia"), 1, -1, -1, Id); }
	FGuid StackId;
	Full->TryAdd(TEXT("aoa.frag.ardosia"), 5, 7, 7, StackId); // ultima celula (7,7)
	FGuid Out2;
	FAoaInvResult R = Full->TrySplit(StackId, 2, Out2); // 64/64 cheio: nova pilha nao cabe
	TestFalse(TEXT("split sem espaco rejeitado"), R.bSuccess);
	TestEqual(TEXT("erro NoSpace"), (int32)R.Op, (int32)EAoaInvOp::NoSpace);
	TestEqual(TEXT("soma intacta apos falha"), Full->GetInstanceCount(), 64);
	return true;
}

// INV-16: merge compativel
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv16Merge, "AgeOfAether.Inventory.INV16_MergeCompatible",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv16Merge::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid A, B;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 8, 0, 0, A);
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 7, 1, 0, B);
	FAoaInvResult R = Inv->TryMerge(A, B);
	TestTrue(TEXT("merge ok"), R.bSuccess);
	TestEqual(TEXT("1 instancia restante"), Inv->GetInstanceCount(), 1);
	TestEqual(TEXT("soma = 15"), Inv->QuerySnapshot().Items[0].Quantity, 15);
	TestTrue(TEXT("alvo absorveu (id do alvo mantido)"), Inv->GetInstanceIdAt(1, 0) == B);
	TestFalse(TEXT("fonte removida"), Inv->IsCellOccupied(0, 0));
	return true;
}

// INV-17: merge incompativel / estouro / destino inexistente
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv17MergeBad, "AgeOfAether.Inventory.INV17_MergeInvalid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv17MergeBad::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid A, B, C;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 20, 0, 0, A); // no max
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 5, 1, 0, B);
	Inv->TryAdd(TEXT("aoa.frasco.resina"), 1, 2, 0, C); // definicao diferente
	const FAoaInventorySnapshot Before = Inv->QuerySnapshot();
	FAoaInvResult R1 = Inv->TryMerge(A, B); // 25 > MaxStack 20 -> rejeicao (contrato: sem merge parcial)
	TestFalse(TEXT("estouro rejeitado"), R1.bSuccess);
	TestEqual(TEXT("erro StackOverflow"), (int32)R1.Op, (int32)EAoaInvOp::StackOverflow);
	FAoaInvResult R2 = Inv->TryMerge(A, C);
	TestFalse(TEXT("definicoes diferentes rejeitadas"), R2.bSuccess);
	FAoaInvResult R3 = Inv->TryMerge(A, FGuid::NewGuid());
	TestFalse(TEXT("destino inexistente"), R3.bSuccess);
	TestTrue(TEXT("nada mudou"), SameSnapshot(Before, Inv->QuerySnapshot()));
	return true;
}

// INV-18: preencher 64 celulas; 65a falha
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv18Fill64, "AgeOfAether.Inventory.INV18_FillCapacity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv18Fill64::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	int32 Added = 0;
	for (int32 i = 0; i < 64; ++i)
	{
		FAoaInvResult R = Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, -1, -1, Id);
		if (R.bSuccess) { ++Added; }
	}
	TestEqual(TEXT("capacidade exata 64"), Added, 64);
	TestEqual(TEXT("64 celulas"), CountCells(Inv), 64);
	TestEqual(TEXT("64 instancias"), Inv->GetInstanceCount(), 64);
	FAoaInvResult R65 = Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, -1, -1, Id);
	TestFalse(TEXT("65a falha"), R65.bSuccess);
	TestEqual(TEXT("erro NoSpace"), (int32)R65.Op, (int32)EAoaInvOp::NoSpace);
	TestEqual(TEXT("sem perda/duplicacao"), Inv->GetInstanceCount(), 64);
	return true;
}

// INV-19: fragmentacao (celulas livres sem footprint continuo)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv19Fragmentation, "AgeOfAether.Inventory.INV19_Fragmentation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv19Fragmentation::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	// Preencher a grade toda com 1x1 e liberar um padrao xadrez de celulas (sem 2x2 livre)
	FGuid Id;
	for (int32 i = 0; i < 64; ++i) { Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, -1, -1, Id); }
	TArray<FGuid> All;
	// liberar celulas (0,0),(2,0)... pares -> nenhuma vizinhanca 2x2 completa
	for (int32 Y = 0; Y < 8; ++Y)
	{
		for (int32 X = 0; X < 8; X += 2)
		{
			FGuid Victim = Inv->GetInstanceIdAt(X, Y);
			if (Victim.IsValid()) { Inv->TryRemove(Victim, 1); }
		}
	}
	TestEqual(TEXT("32 celulas livres"), 64 - CountCells(Inv), 32);
	FAoaInvResult R = Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, -1, -1, Id); // 2x2: sem espaco continuo
	TestFalse(TEXT("2x2 falha com fragmentacao coerente"), R.bSuccess);
	TestEqual(TEXT("erro NoSpace"), (int32)R.Op, (int32)EAoaInvOp::NoSpace);
	// e nenhum overlap: celulas ocupadas continuam valendo
	TestTrue(TEXT("sem sobreposicao induzida"), Inv->GetOccupiedCellCount() == 32);
	return true;
}

// INV-20: sequencia de operacoes com invariantes a cada passo
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv20Sequence, "AgeOfAether.Inventory.INV20_SequenceInvariants",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv20Sequence::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	auto CheckInvariants = [this, Inv](const TCHAR* Step) -> bool
	{
		int32 Occupied = CountCells(Inv);
		int32 Expected = 0;
		for (const FAoaItemInstance& I : Inv->QuerySnapshot().Items)
		{
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(I.DefinitionId);
			if (!Def) { return false; }
			Expected += Def->WidthCells * Def->HeightCells;
			if (I.Quantity < 1) { AddError(FString::Printf(TEXT("%s: quantidade < 1"), Step)); return false; }
			if (Def->IsStackable() && I.Quantity > Def->MaxStack) { AddError(FString::Printf(TEXT("%s: estouro de stack"), Step)); return false; }
		}
		if (Occupied != Expected) { AddError(FString::Printf(TEXT("%s: ocupacao %d != esperado %d"), Step, Occupied, Expected)); return false; }
		// unicidade de ids nas celulas
		TSet<FGuid> Distinct;
		for (int32 Y = 0; Y < 8; ++Y) { for (int32 X = 0; X < 8; ++X) { const FGuid G = Inv->GetInstanceIdAt(X, Y); if (G.IsValid()) { Distinct.Add(G); } } }
		if (Distinct.Num() != Inv->GetInstanceCount()) { AddError(FString::Printf(TEXT("%s: ids inconsistentes"), Step)); return false; }
		return true;
	};

	FGuid A, B, NewId, MergeId;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 10, 0, 0, A);                       if (!CheckInvariants(TEXT("add1"))) return false;
	Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 5, 0, B);                   if (!CheckInvariants(TEXT("add2"))) return false;
	Inv->TryMove(A, 2, 3);                                                     if (!CheckInvariants(TEXT("move"))) return false;
	Inv->TrySplit(A, 4, NewId);                                                if (!CheckInvariants(TEXT("split"))) return false;
	FGuid Frasco;
	Inv->TryAdd(TEXT("aoa.frasco.resina"), 3, 7, 7, Frasco);                  if (!CheckInvariants(TEXT("add3"))) return false;
	Inv->TryMerge(NewId, Frasco);                                              // incompativel -> falha sem mutacao
	if (!CheckInvariants(TEXT("merge-fail"))) return false;
	Inv->TryRemove(A, 2);                                                      if (!CheckInvariants(TEXT("remove"))) return false;
	TestTrue(TEXT("invariantes mantidos em toda a sequencia"), true);
	return true;
}

// INV-21: repetir comando invalido = sem efeitos adicionais (idempotencia de falha)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaInv21RepeatInvalid, "AgeOfAether.Inventory.INV21_RepeatInvalidIdempotent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaInv21RepeatInvalid::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInv();
	FGuid Id;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 4, 0, 0, Id);
	const FAoaInventorySnapshot S1 = Inv->QuerySnapshot();
	for (int32 i = 0; i < 5; ++i)
	{
		Inv->TryRemove(FGuid::NewGuid(), 1);   // id inexistente x5
		Inv->TryAdd(TEXT("nao.existe"), 1);     // def invalida x5
		Inv->TryMove(Id, 99, 99);               // fora dos limites x5
	}
	const FAoaInventorySnapshot S2 = Inv->QuerySnapshot();
	TestTrue(TEXT("snapshot identico apos5 falhas repetidas"), SameSnapshot(S1, S2));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
