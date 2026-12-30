#include "Social/AoaSocialComponent.h"
#include "Engine/World.h"

UAoaSocialComponent::UAoaSocialComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	GuildMark.SetNumZeroed(32);
	// Dados sinteticos locais para ranking (sem rede/servidor): 2 entradas de referencia.
	FAoaRankingEntry Bia; Bia.Name = TEXT("Bia"); Bia.Level = 5; Bia.XP = 120; Bia.Score = 300;
	FAoaRankingEntry Cael; Cael.Name = TEXT("Cael"); Cael.Level = 7; Cael.XP = 400; Cael.Score = 600;
	Ranking.Add(Bia);
	Ranking.Add(Cael);
	SortRanking();
}

double UAoaSocialComponent::GetWorldNow() const
{
	if (DebugClockOverride >= 0.0) { return DebugClockOverride; }
	const UWorld* W = GetWorld();
	return W ? static_cast<double>(W->GetTimeSeconds()) : 0.0;
}

void UAoaSocialComponent::SetPlayerName(const FString& Name)
{
	FString Clean;
	if (NormalizeName(Name, Clean)) { PlayerName = Clean; BroadcastChanged(); }
}

const TCHAR* UAoaSocialComponent::ChannelName(EAoaChatChannel Channel)
{
	switch (Channel)
	{
	case EAoaChatChannel::General: return TEXT("GERAL");
	case EAoaChatChannel::System: return TEXT("SISTEMA");
	case EAoaChatChannel::Combat: return TEXT("COMBATE");
	case EAoaChatChannel::Loot: return TEXT("LOOT");
	case EAoaChatChannel::Merchant: return TEXT("MERCADOR");
	case EAoaChatChannel::Party: return TEXT("GRUPO");
	case EAoaChatChannel::Guild: return TEXT("GUILDA");
	case EAoaChatChannel::Whisper: return TEXT("PRIVADO");
	default: return TEXT("?");
	}
}

const TCHAR* UAoaSocialComponent::GuildRankName(EAoaGuildRank Rank)
{
	switch (Rank)
	{
	case EAoaGuildRank::Leader: return TEXT("Lider");
	case EAoaGuildRank::Officer: return TEXT("Oficial");
	default: return TEXT("Membro");
	}
}

bool UAoaSocialComponent::NormalizeName(const FString& In, FString& Out)
{
	Out = In.TrimStartAndEnd();
	if (Out.IsEmpty() || Out.Len() > 24) { Out.Empty(); return false; }
	for (TCHAR C : Out)
	{
		if (C == TEXT('\n') || C == TEXT('\r') || C == TEXT('\t') || C < 32) { Out.Empty(); return false; }
	}
	return true;
}

bool UAoaSocialComponent::NormalizeText(const FString& In, FString& Out)
{
	Out = In.TrimStartAndEnd();
	if (Out.IsEmpty()) { return false; }
	Out.ReplaceInline(TEXT("\r\n"), TEXT(" "));
	Out.ReplaceInline(TEXT("\n"), TEXT(" "));
	Out.ReplaceInline(TEXT("\r"), TEXT(" "));
	Out.ReplaceInline(TEXT("\t"), TEXT(" "));
	return !Out.IsEmpty();
}

void UAoaSocialComponent::AppendMessage(EAoaChatChannel Channel, const FString& Sender, const FString& Text, const FString& Target, double Now, bool bCountUnread)
{
	FAoaChatMessage Msg;
	Msg.Seq = NextSeq++;
	Msg.Channel = Channel;
	Msg.Sender = Sender;
	Msg.Text = Text;
	Msg.Target = Target;
	Msg.TimeSeconds = Now;
	ChatLog.Add(Msg);
	while (ChatLog.Num() > MaxChatEntries) { ChatLog.RemoveAt(0, 1, EAllowShrinking::No); }
	const int32 ChIdx = static_cast<int32>(Channel);
	if (bCountUnread && ChIdx >= 0 && ChIdx < static_cast<int32>(EAoaChatChannel::Count)) { ++Unread[ChIdx]; }
}

void UAoaSocialComponent::BroadcastChanged()
{
	OnSocialChanged.Broadcast();
}

// ---------------------------------------------------------------- Chat
FAoaSocialResult UAoaSocialComponent::SendChat(EAoaChatChannel Channel, const FString& Text, const FString& Target, double NowSeconds)
{
	const int32 ChIdx = static_cast<int32>(Channel);
	if (ChIdx < 0 || ChIdx >= static_cast<int32>(EAoaChatChannel::Count)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInChannel, TEXT("canal invalido")); }
	if (Channel != EAoaChatChannel::General && Channel != EAoaChatChannel::Party && Channel != EAoaChatChannel::Guild && Channel != EAoaChatChannel::Whisper)
	{
		return FAoaSocialResult::MakeError(EAoaSocialCode::NotInChannel, FString::Printf(TEXT("canal %s e somente leitura"), ChannelName(Channel)));
	}
	FString Clean; if (!NormalizeText(Text, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidText, TEXT("mensagem vazia")); }
	if (Clean.Len() > MaxChatTextLength) { return FAoaSocialResult::MakeError(EAoaSocialCode::TextTooLong, FString::Printf(TEXT("mensagem excede %d caracteres"), MaxChatTextLength)); }
	const double Now = NowSeconds >= 0.0 ? NowSeconds : GetWorldNow();
	if (IsMuted(PlayerName, Now)) { return FAoaSocialResult::MakeError(EAoaSocialCode::Muted, TEXT("voce esta silenciado")); }
	FString CleanTarget;
	if (Channel == EAoaChatChannel::Whisper)
	{
		if (!NormalizeName(Target, CleanTarget) || CleanTarget == PlayerName) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("destinatario invalido para sussurro")); }
	}
	if (Channel == EAoaChatChannel::Party && !IsInParty(PlayerName)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInParty, TEXT("entre em um grupo para falar no canal de grupo")); }
	if (Channel == EAoaChatChannel::Guild)
	{
		if (!IsInGuild(PlayerName)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("entre em uma guilda para falar no canal de guilda")); }
		if (!HasPermission(PlayerName, EAoaSocialPermission::Chat)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("sem permissao de chat na guilda")); }
	}
	if (Now >= LastPlayerChatTime && (Now - LastPlayerChatTime) < 0.25 && LastPlayerChatTime > -100.0)
	{
		return FAoaSocialResult::MakeError(EAoaSocialCode::RateLimited, TEXT("aguarde antes de enviar outra mensagem"));
	}
	LastPlayerChatTime = Now;
	AppendMessage(Channel, PlayerName, Clean, CleanTarget, Now, false);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("[%s] mensagem enviada"), ChannelName(Channel)));
}

FAoaSocialResult UAoaSocialComponent::ReceiveChat(EAoaChatChannel Channel, const FString& Sender, const FString& Text, const FString& Target, double NowSeconds)
{
	const int32 ChIdx = static_cast<int32>(Channel);
	if (ChIdx < 0 || ChIdx >= static_cast<int32>(EAoaChatChannel::Count)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInChannel, TEXT("canal invalido")); }
	FString CleanSender; if (!NormalizeName(Sender, CleanSender)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("remetente invalido")); }
	FString Clean; if (!NormalizeText(Text, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidText, TEXT("mensagem vazia")); }
	if (Clean.Len() > MaxChatTextLength) { Clean = Clean.Left(MaxChatTextLength); }
	const double Now = NowSeconds >= 0.0 ? NowSeconds : GetWorldNow();
	if (IsIgnored(CleanSender)) { return FAoaSocialResult::MakeError(EAoaSocialCode::Ignored, FString::Printf(TEXT("%s esta na lista de ignorados"), *CleanSender)); }
	if (IsMuted(CleanSender, Now)) { return FAoaSocialResult::MakeError(EAoaSocialCode::Muted, FString::Printf(TEXT("%s esta silenciado"), *CleanSender)); }
	FString CleanTarget = Target.TrimStartAndEnd();
	if (Channel == EAoaChatChannel::Whisper && !CleanTarget.IsEmpty() && CleanTarget != PlayerName)
	{
		return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("sussurro destinado a outro jogador"));
	}
	AppendMessage(Channel, CleanSender, Clean, CleanTarget, Now, true);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(TEXT("mensagem recebida"));
}

FAoaSocialResult UAoaSocialComponent::SystemMessage(const FString& Text, double NowSeconds)
{
	FString Clean; if (!NormalizeText(Text, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidText, TEXT("mensagem vazia")); }
	if (Clean.Len() > MaxChatTextLength) { Clean = Clean.Left(MaxChatTextLength); }
	const double Now = NowSeconds >= 0.0 ? NowSeconds : GetWorldNow();
	AppendMessage(EAoaChatChannel::System, TEXT("Sistema"), Clean, FString(), Now, true);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(TEXT("mensagem de sistema registrada"));
}

TArray<FAoaChatMessage> UAoaSocialComponent::GetChatLogFor(EAoaChatChannel Channel, int32 MaxLines) const
{
	TArray<FAoaChatMessage> Out;
	for (const FAoaChatMessage& M : ChatLog) { if (M.Channel == Channel) { Out.Add(M); } }
	if (MaxLines > 0 && Out.Num() > MaxLines) { Out.RemoveAt(0, Out.Num() - MaxLines); }
	return Out;
}

FString UAoaSocialComponent::FormatRecentChat(int32 MaxLines) const
{
	FString Out;
	const int32 Start = MaxLines > 0 ? FMath::Max(0, ChatLog.Num() - MaxLines) : 0;
	for (int32 i = Start; i < ChatLog.Num(); ++i)
	{
		const FAoaChatMessage& M = ChatLog[i];
		FString Line;
		if (M.Channel == EAoaChatChannel::System) { Line = FString::Printf(TEXT("[SISTEMA] %s"), *M.Text); }
		else if (M.Channel == EAoaChatChannel::Whisper) { Line = FString::Printf(TEXT("[PRIVADO] %s: %s"), *M.Sender, *M.Text); }
		else { Line = FString::Printf(TEXT("[%s] %s: %s"), ChannelName(M.Channel), *M.Sender, *M.Text); }
		Out += (Out.IsEmpty() ? Line : TEXT("\n") + Line);
	}
	return Out;
}

FString UAoaSocialComponent::FormatChatForChannel(EAoaChatChannel Channel, int32 MaxLines) const
{
	const TArray<FAoaChatMessage> Lines = GetChatLogFor(Channel, MaxLines);
	FString Out;
	for (const FAoaChatMessage& M : Lines)
	{
		const FString Line = (Channel == EAoaChatChannel::System)
			? FString::Printf(TEXT("[SISTEMA] %s"), *M.Text)
			: FString::Printf(TEXT("[%s] %s: %s"), ChannelName(Channel), *M.Sender, *M.Text);
		Out += (Out.IsEmpty() ? Line : TEXT("\n") + Line);
	}
	return Out;
}

int32 UAoaSocialComponent::GetUnread(EAoaChatChannel Channel) const
{
	const int32 Idx = static_cast<int32>(Channel);
	return (Idx >= 0 && Idx < static_cast<int32>(EAoaChatChannel::Count)) ? Unread[Idx] : 0;
}

int32 UAoaSocialComponent::GetUnreadTotal() const
{
	int32 Total = 0;
	for (int32 i = 0; i < static_cast<int32>(EAoaChatChannel::Count); ++i) { Total += Unread[i]; }
	return Total;
}

void UAoaSocialComponent::MarkChannelRead(EAoaChatChannel Channel)
{
	const int32 Idx = static_cast<int32>(Channel);
	if (Idx >= 0 && Idx < static_cast<int32>(EAoaChatChannel::Count)) { Unread[Idx] = 0; }
}

FAoaSocialResult UAoaSocialComponent::MutePlayer(const FString& Name, double DurationSeconds, double NowSeconds)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (DurationSeconds <= 0.0) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("duracao invalida")); }
	const double Now = NowSeconds >= 0.0 ? NowSeconds : GetWorldNow();
	MutedUntil.Add(Clean, Now + DurationSeconds);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s silenciado por %.0fs"), *Clean, DurationSeconds));
}

void UAoaSocialComponent::UnmutePlayer(const FString& Name)
{
	FString Clean;
	if (NormalizeName(Name, Clean)) { MutedUntil.Remove(Clean); BroadcastChanged(); }
}

bool UAoaSocialComponent::IsMuted(const FString& Name, double NowSeconds) const
{
	const double* Until = MutedUntil.Find(Name);
	if (!Until) { return false; }
	const double Now = NowSeconds >= 0.0 ? NowSeconds : GetWorldNow();
	return Now < *Until;
}

FAoaSocialResult UAoaSocialComponent::IgnorePlayer(const FString& Name)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (Clean == PlayerName) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("nao e possivel ignorar a si mesmo")); }
	IgnoredPlayers.Add(Clean);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s bloqueado no chat"), *Clean));
}

FAoaSocialResult UAoaSocialComponent::UnignorePlayer(const FString& Name)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IgnoredPlayers.Remove(Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("jogador nao estava ignorado")); }
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(TEXT("jogador desbloqueado"));
}

bool UAoaSocialComponent::IsIgnored(const FString& Name) const
{
	return IgnoredPlayers.Contains(Name);
}

// ---------------------------------------------------------------- Grupo
FAoaSocialMember* UAoaSocialComponent::FindPartyMember(const FString& Name)
{
	for (FAoaSocialMember& M : PartyMembers) { if (M.Name == Name) { return &M; } }
	return nullptr;
}

FAoaSocialResult UAoaSocialComponent::CreateParty(const FString& LeaderName, int32 LeaderLevel)
{
	FString Clean; if (!NormalizeName(LeaderName, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (LeaderLevel < 1) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("nivel invalido")); }
	if (!PartyLeader.IsEmpty() || PartyMembers.Num() > 0) { return FAoaSocialResult::MakeError(EAoaSocialCode::AlreadyInParty, TEXT("ja existe um grupo ativo")); }
	FAoaSocialMember Leader; Leader.Name = Clean; Leader.Level = LeaderLevel; Leader.bOnline = true;
	PartyMembers.Add(Leader);
	PartyLeader = Clean;
	PartyInvites.Empty();
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Grupo criado por %s"), *Clean));
}

FAoaSocialResult UAoaSocialComponent::InviteToParty(const FString& Requester, const FString& TargetName, int32 TargetLevel)
{
	FString Req, Target;
	if (!NormalizeName(Requester, Req) || !NormalizeName(TargetName, Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (TargetLevel < 1) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("nivel invalido")); }
	if (!IsInParty(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInParty, TEXT("remetente nao esta em grupo")); }
	if (PartyLeader != Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotLeader, TEXT("somente o lider convida")); }
	if (Target == Req || IsInParty(Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::AlreadyInParty, TEXT("jogador ja esta no grupo")); }
	for (const FAoaSocialMember& I : PartyInvites) { if (I.Name == Target) { return FAoaSocialResult::MakeError(EAoaSocialCode::InviteExists, TEXT("convite ja pendente")); } }
	if (PartyMembers.Num() >= MaxPartyMembers) { return FAoaSocialResult::MakeError(EAoaSocialCode::PartyFull, TEXT("grupo cheio")); }
	FAoaSocialMember Inv; Inv.Name = Target; Inv.Level = TargetLevel; Inv.bOnline = true;
	PartyInvites.Add(Inv);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Convite de grupo enviado a %s"), *Target));
}

FAoaSocialResult UAoaSocialComponent::AcceptPartyInvite(const FString& TargetName)
{
	FString Clean; if (!NormalizeName(TargetName, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	int32 InvIdx = INDEX_NONE;
	for (int32 i = 0; i < PartyInvites.Num(); ++i) { if (PartyInvites[i].Name == Clean) { InvIdx = i; break; } }
	if (InvIdx == INDEX_NONE) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInvited, TEXT("sem convite de grupo")); }
	if (IsInParty(Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::AlreadyInParty, TEXT("jogador ja esta no grupo")); }
	if (PartyMembers.Num() >= MaxPartyMembers) { return FAoaSocialResult::MakeError(EAoaSocialCode::PartyFull, TEXT("grupo cheio")); }
	PartyMembers.Add(PartyInvites[InvIdx]);
	PartyInvites.RemoveAt(InvIdx);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s entrou no grupo"), *Clean));
}

FAoaSocialResult UAoaSocialComponent::LeaveParty(const FString& Name)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	const int32 Idx = PartyMembers.IndexOfByPredicate([&Clean](const FAoaSocialMember& M) { return M.Name == Clean; });
	if (Idx == INDEX_NONE) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInParty, TEXT("jogador nao esta em grupo")); }
	if (PartyLeader == Clean)
	{
		if (PartyMembers.Num() > 1)
		{
			FString NewLeader;
			for (int32 i = 0; i < PartyMembers.Num(); ++i) { if (i != Idx) { NewLeader = PartyMembers[i].Name; break; } }
			PartyLeader = NewLeader;
			PartyMembers.RemoveAt(Idx);
		}
		else
		{
			PartyMembers.Empty();
			PartyInvites.Empty();
			PartyLeader.Empty();
		}
	}
	else
	{
		PartyMembers.RemoveAt(Idx);
	}
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s saiu do grupo"), *Clean));
}

FAoaSocialResult UAoaSocialComponent::KickFromParty(const FString& Requester, const FString& TargetName)
{
	FString Req, Target;
	if (!NormalizeName(Requester, Req) || !NormalizeName(TargetName, Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInParty(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInParty, TEXT("remetente nao esta em grupo")); }
	if (PartyLeader != Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotLeader, TEXT("somente o lider pode remover")); }
	if (Target == Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("use sair do grupo")); }
	const int32 Idx = PartyMembers.IndexOfByPredicate([&Target](const FAoaSocialMember& M) { return M.Name == Target; });
	if (Idx == INDEX_NONE) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("membro nao encontrado")); }
	PartyMembers.RemoveAt(Idx);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s removido do grupo"), *Target));
}

FAoaSocialResult UAoaSocialComponent::TransferPartyLeader(const FString& Requester, const FString& NewLeader)
{
	FString Req, NewL;
	if (!NormalizeName(Requester, Req) || !NormalizeName(NewLeader, NewL)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInParty(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInParty, TEXT("remetente nao esta em grupo")); }
	if (PartyLeader != Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotLeader, TEXT("somente o lider transfere a lideranca")); }
	if (NewL == Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("ja e o lider")); }
	if (!IsInParty(NewL)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("membro nao encontrado")); }
	PartyLeader = NewL;
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Lideranca transferida para %s"), *NewL));
}

FAoaSocialResult UAoaSocialComponent::DisbandParty(const FString& Requester)
{
	FString Req; if (!NormalizeName(Requester, Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInParty(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInParty, TEXT("remetente nao esta em grupo")); }
	if (PartyLeader != Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotLeader, TEXT("somente o lider desfaz o grupo")); }
	PartyMembers.Empty();
	PartyInvites.Empty();
	PartyLeader.Empty();
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(TEXT("Grupo desfeito"));
}

bool UAoaSocialComponent::IsInParty(const FString& Name) const
{
	return PartyMembers.ContainsByPredicate([&Name](const FAoaSocialMember& M) { return M.Name == Name; });
}

FString UAoaSocialComponent::FormatParty() const
{
	if (PartyMembers.Num() == 0) { return TEXT("Sem grupo"); }
	FString Names;
	for (const FAoaSocialMember& M : PartyMembers) { Names += (Names.IsEmpty() ? M.Name : TEXT(", ") + M.Name); }
	FString Out = FString::Printf(TEXT("Lider: %s | %d/%d: %s"), *PartyLeader, PartyMembers.Num(), MaxPartyMembers, *Names);
	if (PartyInvites.Num() > 0) { Out += FString::Printf(TEXT(" | convites: %d"), PartyInvites.Num()); }
	return Out;
}

// ---------------------------------------------------------------- Amigos
FAoaSocialResult UAoaSocialComponent::AddFriend(const FString& Name, int32 Level)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (Clean == PlayerName) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("nao e possivel adicionar a si mesmo")); }
	if (IsFriend(Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::AlreadyFriend, TEXT("ja e amigo")); }
	if (Friends.Num() >= MaxFriends) { return FAoaSocialResult::MakeError(EAoaSocialCode::FriendLimit, TEXT("lista de amigos cheia")); }
	FAoaSocialMember F; F.Name = Clean; F.Level = FMath::Max(1, Level); F.bOnline = true;
	Friends.Add(F);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s adicionado aos amigos"), *Clean));
}

FAoaSocialResult UAoaSocialComponent::RemoveFriend(const FString& Name)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	const int32 Idx = Friends.IndexOfByPredicate([&Clean](const FAoaSocialMember& M) { return M.Name == Clean; });
	if (Idx == INDEX_NONE) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("amigo nao encontrado")); }
	Friends.RemoveAt(Idx);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s removido dos amigos"), *Clean));
}

FAoaSocialResult UAoaSocialComponent::SetFriendOnline(const FString& Name, bool bOnline)
{
	for (FAoaSocialMember& M : Friends) { if (M.Name == Name) { M.bOnline = bOnline; BroadcastChanged(); return FAoaSocialResult::MakeOk(TEXT("status atualizado")); } }
	return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("amigo nao encontrado"));
}

bool UAoaSocialComponent::IsFriend(const FString& Name) const
{
	return Friends.ContainsByPredicate([&Name](const FAoaSocialMember& M) { return M.Name == Name; });
}

FString UAoaSocialComponent::FormatFriends() const
{
	if (Friends.Num() == 0) { return TEXT("Sem amigos"); }
	FString Out;
	for (const FAoaSocialMember& M : Friends)
	{
		Out += (Out.IsEmpty() ? FString() : TEXT(" | ")) + FString::Printf(TEXT("%s Nv%d (%s)"), *M.Name, M.Level, M.bOnline ? TEXT("online") : TEXT("offline"));
	}
	return Out;
}

// ---------------------------------------------------------------- Guilda
FAoaGuildMember* UAoaSocialComponent::FindGuildMember(const FString& Name)
{
	for (FAoaGuildMember& M : GuildMembers) { if (M.Name == Name) { return &M; } }
	return nullptr;
}

const FAoaGuildMember* UAoaSocialComponent::FindGuildMember(const FString& Name) const
{
	for (const FAoaGuildMember& M : GuildMembers) { if (M.Name == Name) { return &M; } }
	return nullptr;
}

FAoaSocialResult UAoaSocialComponent::CreateGuild(const FString& InGuildName, const FString& LeaderName, int32 LeaderLevel)
{
	FString CleanGuild, CleanLeader;
	if (!NormalizeName(InGuildName, CleanGuild)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome de guilda invalido")); }
	if (!NormalizeName(LeaderName, CleanLeader)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome de lider invalido")); }
	if (LeaderLevel < 1) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("nivel invalido")); }
	if (!GuildName.IsEmpty() || GuildMembers.Num() > 0) { return FAoaSocialResult::MakeError(EAoaSocialCode::GuildNameTaken, TEXT("ja existe uma guilda local ativa")); }
	if (IsInGuild(CleanLeader)) { return FAoaSocialResult::MakeError(EAoaSocialCode::AlreadyInGuild, TEXT("ja esta em uma guilda")); }
	GuildName = CleanGuild;
	GuildMembers.Empty();
	GuildInvites.Empty();
	ClearGuildRelations();
	GuildMark.SetNumZeroed(32);
	FAoaGuildMember Leader; Leader.Name = CleanLeader; Leader.Level = LeaderLevel; Leader.bOnline = true; Leader.Rank = EAoaGuildRank::Leader;
	GuildMembers.Add(Leader);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Guilda %s criada por %s"), *GuildName, *CleanLeader));
}

FAoaSocialResult UAoaSocialComponent::InviteToGuild(const FString& Requester, const FString& TargetName, int32 TargetLevel)
{
	FString Req, Target;
	if (!NormalizeName(Requester, Req) || !NormalizeName(TargetName, Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("remetente nao esta na guilda")); }
	if (!HasPermission(Req, EAoaSocialPermission::Invite)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("sem permissao para convidar")); }
	if (Target == Req || IsInGuild(Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::AlreadyInGuild, TEXT("jogador ja esta na guilda")); }
	for (const FAoaSocialMember& I : GuildInvites) { if (I.Name == Target) { return FAoaSocialResult::MakeError(EAoaSocialCode::InviteExists, TEXT("convite ja pendente")); } }
	if (GuildMembers.Num() >= MaxGuildMembers) { return FAoaSocialResult::MakeError(EAoaSocialCode::GuildFull, TEXT("guilda cheia")); }
	FAoaSocialMember Inv; Inv.Name = Target; Inv.Level = FMath::Max(1, TargetLevel); Inv.bOnline = true;
	GuildInvites.Add(Inv);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Convite de guilda enviado a %s"), *Target));
}

FAoaSocialResult UAoaSocialComponent::AcceptGuildInvite(const FString& Name)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	int32 InvIdx = INDEX_NONE;
	for (int32 i = 0; i < GuildInvites.Num(); ++i) { if (GuildInvites[i].Name == Clean) { InvIdx = i; break; } }
	if (InvIdx == INDEX_NONE) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInvited, TEXT("sem convite de guilda")); }
	if (IsInGuild(Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::AlreadyInGuild, TEXT("jogador ja esta na guilda")); }
	if (GuildMembers.Num() >= MaxGuildMembers) { return FAoaSocialResult::MakeError(EAoaSocialCode::GuildFull, TEXT("guilda cheia")); }
	FAoaGuildMember M; M.Name = Clean; M.Level = GuildInvites[InvIdx].Level; M.bOnline = true; M.Rank = EAoaGuildRank::Member;
	GuildMembers.Add(M);
	GuildInvites.RemoveAt(InvIdx);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s entrou na guilda %s"), *Clean, *GuildName));
}

FAoaSocialResult UAoaSocialComponent::KickFromGuild(const FString& Requester, const FString& TargetName)
{
	FString Req, Target;
	if (!NormalizeName(Requester, Req) || !NormalizeName(TargetName, Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("remetente nao esta na guilda")); }
	if (!HasPermission(Req, EAoaSocialPermission::Kick)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("sem permissao para expulsar")); }
	if (Target == Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("use sair da guilda")); }
	FAoaGuildMember* ReqM = FindGuildMember(Req);
	FAoaGuildMember* TargetM = FindGuildMember(Target);
	if (!TargetM) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("membro nao encontrado")); }
	if (TargetM->Rank == EAoaGuildRank::Leader) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("nao e possivel expulsar o lider")); }
	if (ReqM && ReqM->Rank == EAoaGuildRank::Officer && TargetM->Rank == EAoaGuildRank::Officer) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("oficial nao expulsa outro oficial")); }
	GuildMembers.RemoveAll([&Target](const FAoaGuildMember& M) { return M.Name == Target; });
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s expulso da guilda"), *Target));
}

FAoaSocialResult UAoaSocialComponent::SetGuildRank(const FString& Requester, const FString& TargetName, EAoaGuildRank NewRank)
{
	FString Req, Target;
	if (!NormalizeName(Requester, Req) || !NormalizeName(TargetName, Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("remetente nao esta na guilda")); }
	if (!HasPermission(Req, EAoaSocialPermission::Promote)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("somente o lider altera cargos")); }
	if (Target == Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("use transferir lideranca")); }
	if (NewRank == EAoaGuildRank::Leader) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRank, TEXT("use transferir lideranca")); }
	FAoaGuildMember* M = FindGuildMember(Target);
	if (!M) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("membro nao encontrado")); }
	M->Rank = NewRank;
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s agora e %s"), *Target, GuildRankName(NewRank)));
}

FAoaSocialResult UAoaSocialComponent::TransferGuildLeadership(const FString& Requester, const FString& NewLeader)
{
	FString Req, NewL;
	if (!NormalizeName(Requester, Req) || !NormalizeName(NewLeader, NewL)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("remetente nao esta na guilda")); }
	if (!HasPermission(Req, EAoaSocialPermission::Disband)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("somente o lider transfere a lideranca")); }
	if (NewL == Req) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("ja e o lider")); }
	FAoaGuildMember* OldM = FindGuildMember(Req);
	FAoaGuildMember* NewM = FindGuildMember(NewL);
	if (!NewM) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("membro nao encontrado")); }
	if (OldM) { OldM->Rank = EAoaGuildRank::Officer; }
	NewM->Rank = EAoaGuildRank::Leader;
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Lideranca da guilda transferida para %s"), *NewL));
}

FAoaSocialResult UAoaSocialComponent::LeaveGuild(const FString& Name)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	const FAoaGuildMember* M = FindGuildMember(Clean);
	if (!M) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("jogador nao esta na guilda")); }
	if (M->Rank == EAoaGuildRank::Leader)
	{
		FString NewLeader;
		for (const FAoaGuildMember& Other : GuildMembers) { if (Other.Name != Clean) { NewLeader = Other.Name; break; } }
		GuildMembers.RemoveAll([&Clean](const FAoaGuildMember& X) { return X.Name == Clean; });
		if (NewLeader.IsEmpty())
		{
			GuildMembers.Empty();
			GuildInvites.Empty();
			GuildName.Empty();
			ClearGuildRelations();
			GuildMark.SetNumZeroed(32);
		}
		else
		{
			if (FAoaGuildMember* NewM = FindGuildMember(NewLeader)) { NewM->Rank = EAoaGuildRank::Leader; }
		}
	}
	else
	{
		GuildMembers.RemoveAll([&Clean](const FAoaGuildMember& X) { return X.Name == Clean; });
	}
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("%s saiu da guilda"), *Clean));
}

FAoaSocialResult UAoaSocialComponent::DisbandGuild(const FString& Requester)
{
	FString Req; if (!NormalizeName(Requester, Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("remetente nao esta na guilda")); }
	if (!HasPermission(Req, EAoaSocialPermission::Disband)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("somente o lider desfaz a guilda")); }
	GuildName.Empty();
	GuildMembers.Empty();
	GuildInvites.Empty();
	ClearGuildRelations();
	GuildMark.SetNumZeroed(32);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(TEXT("Guilda desfeita"));
}

bool UAoaSocialComponent::IsInGuild(const FString& Name) const
{
	return FindGuildMember(Name) != nullptr;
}

bool UAoaSocialComponent::GetGuildRank(const FString& Name, EAoaGuildRank& OutRank) const
{
	if (const FAoaGuildMember* M = FindGuildMember(Name)) { OutRank = M->Rank; return true; }
	return false;
}

bool UAoaSocialComponent::HasPermission(const FString& Name, EAoaSocialPermission Permission) const
{
	const FAoaGuildMember* M = FindGuildMember(Name);
	if (!M) { return false; }
	switch (Permission)
	{
	case EAoaSocialPermission::Chat: return true;
	case EAoaSocialPermission::Invite:
	case EAoaSocialPermission::Kick: return M->Rank == EAoaGuildRank::Leader || M->Rank == EAoaGuildRank::Officer;
	case EAoaSocialPermission::Promote:
	case EAoaSocialPermission::Disband: return M->Rank == EAoaGuildRank::Leader;
	default: return false;
	}
}

FString UAoaSocialComponent::FormatGuild() const
{
	if (GuildName.IsEmpty() || GuildMembers.Num() == 0) { return TEXT("Sem guilda"); }
	FString Members;
	for (const FAoaGuildMember& M : GuildMembers)
	{
		Members += (Members.IsEmpty() ? FString() : TEXT(", ")) + FString::Printf(TEXT("%s(%s)"), *M.Name, GuildRankName(M.Rank));
	}
	FString Out = FString::Printf(TEXT("%s | %d/%d: %s"), *GuildName, GuildMembers.Num(), MaxGuildMembers, *Members);
	if (GuildAllies.Num() > 0)
	{
		FString A;
		for (const FAoaGuildRelation& R : GuildAllies) { A += (A.IsEmpty() ? FString() : TEXT(", ")) + R.Name; }
		Out += FString::Printf(TEXT(" | aliados: %s"), *A);
	}
	if (GuildRivals.Num() > 0)
	{
		FString Rv;
		for (const FAoaGuildRelation& R : GuildRivals) { Rv += (Rv.IsEmpty() ? FString() : TEXT(", ")) + R.Name; }
		Out += FString::Printf(TEXT(" | rivais: %s"), *Rv);
	}
	return Out;
}

void UAoaSocialComponent::ClearGuildRelations()
{
	GuildAllies.Empty();
	GuildRivals.Empty();
	GuildRelationsPending.Empty();
	SyncedUnionGuild.Empty();
	SyncedRivalGuild.Empty();
}

bool UAoaSocialComponent::IsGuildAlly(const FString& InName) const
{
	for (const FAoaGuildRelation& R : GuildAllies) { if (R.Name.Equals(InName, ESearchCase::IgnoreCase)) { return true; } }
	return false;
}

bool UAoaSocialComponent::IsGuildRival(const FString& InName) const
{
	for (const FAoaGuildRelation& R : GuildRivals) { if (R.Name.Equals(InName, ESearchCase::IgnoreCase)) { return true; } }
	return false;
}

FString UAoaSocialComponent::FormatGuildRelations() const
{
	auto Join = [](const TArray<FAoaGuildRelation>& Arr)
	{
		FString S;
		for (const FAoaGuildRelation& R : Arr) { S += (S.IsEmpty() ? FString() : TEXT(",")) + R.Name; }
		return S;
	};
	return FString::Printf(TEXT("aliados=%d[%s] rivais=%d[%s] pendentes=%d[%s]"),
		GuildAllies.Num(), *Join(GuildAllies), GuildRivals.Num(), *Join(GuildRivals), GuildRelationsPending.Num(), *Join(GuildRelationsPending));
}

void UAoaSocialComponent::SetGuildMark(const TArray<uint8>& InMark)
{
	GuildMark.SetNumZeroed(32);
	const int32 N = FMath::Min(InMark.Num(), 32);
	if (N > 0) { FMemory::Memcpy(GuildMark.GetData(), InMark.GetData(), N); }
	BroadcastChanged();
}

FString UAoaSocialComponent::GetGuildMarkHex() const
{
	return AoaGuildWire::BytesHex(GuildMark, 32);
}

FAoaSocialResult UAoaSocialComponent::ProposeGuildAlliance(const FString& Requester, const FString& TargetGuild, int32 TargetMembers)
{
	FString Req, Target;
	if (!NormalizeName(Requester, Req) || !NormalizeName(TargetGuild, Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("remetente nao esta na guilda")); }
	if (!HasPermission(Req, EAoaSocialPermission::Disband)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("somente o lider propoe alianca")); }
	if (Target.Equals(GuildName, ESearchCase::IgnoreCase)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("nao e possivel aliar a propria guilda")); }
	if (IsGuildAlly(Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("guilda ja e aliada")); }
	if (IsGuildRival(Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("guilda rival nao pode ser aliada")); }
	for (const FAoaGuildRelation& R : GuildRelationsPending) { if (R.Name.Equals(Target, ESearchCase::IgnoreCase)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InviteExists, TEXT("solicitacao de alianca ja pendente")); } }
	if (GuildAllies.Num() + GuildRelationsPending.Num() >= MaxGuildAllies) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("limite de aliancas atingido")); }
	FAoaGuildRelation R; R.Name = Target; R.Members = FMath::Max(0, TargetMembers); R.bPending = true;
	GuildRelationsPending.Add(R);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Solicitacao de alianca enviada a %s"), *Target));
}

FAoaSocialResult UAoaSocialComponent::AnswerGuildAlliance(const FString& Responder, bool bAccept)
{
	FString Clean; if (!NormalizeName(Responder, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("respondente nao esta na guilda")); }
	if (!HasPermission(Clean, EAoaSocialPermission::Disband)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("somente o lider responde alianca")); }
	if (GuildRelationsPending.Num() == 0) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("nenhuma solicitacao de alianca pendente")); }
	const FAoaGuildRelation Req = GuildRelationsPending[0];
	GuildRelationsPending.RemoveAt(0);
	if (!bAccept)
	{
		BroadcastChanged();
		return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Alianca com %s recusada"), *Req.Name));
	}
	if (IsGuildAlly(Req.Name))
	{
		// UE-CP-116: 0x52 sincronizado pode adicionar a alianca antes do E6; nao duplicar
		BroadcastChanged();
		return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Alianca com %s ja estava firmada"), *Req.Name));
	}
	if (GuildAllies.Num() >= MaxGuildAllies) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("limite de aliancas atingido")); }
	FAoaGuildRelation R = Req; R.bPending = false;
	GuildAllies.Add(R);
	// aceitar alianca desfaz rivalidade previa com a mesma guilda
	GuildRivals.RemoveAll([&R](const FAoaGuildRelation& X) { return X.Name.Equals(R.Name, ESearchCase::IgnoreCase); });
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Alianca firmada com %s"), *R.Name));
}

FAoaSocialResult UAoaSocialComponent::DeclareGuildRival(const FString& Requester, const FString& TargetGuild, int32 TargetMembers)
{
	FString Req, Target;
	if (!NormalizeName(Requester, Req) || !NormalizeName(TargetGuild, Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("remetente nao esta na guilda")); }
	if (!HasPermission(Req, EAoaSocialPermission::Disband)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("somente o lider declara rival")); }
	if (Target.Equals(GuildName, ESearchCase::IgnoreCase)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("nao e possivel declarar a propria guilda como rival")); }
	if (IsGuildRival(Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("guilda ja e rival")); }
	if (GuildRivals.Num() >= MaxGuildRivals) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("limite de rivais atingido")); }
	// declarar rival desfaz alianca e solicitacoes pendentes com a mesma guilda
	GuildAllies.RemoveAll([&Target](const FAoaGuildRelation& X) { return X.Name.Equals(Target, ESearchCase::IgnoreCase); });
	GuildRelationsPending.RemoveAll([&Target](const FAoaGuildRelation& X) { return X.Name.Equals(Target, ESearchCase::IgnoreCase); });
	FAoaGuildRelation R; R.Name = Target; R.Members = FMath::Max(0, TargetMembers); R.bPending = false;
	GuildRivals.Add(R);
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Guilda %s declarada rival"), *Target));
}

FAoaSocialResult UAoaSocialComponent::RemoveGuildRelation(const FString& Requester, const FString& TargetGuild)
{
	FString Req, Target;
	if (!NormalizeName(Requester, Req) || !NormalizeName(TargetGuild, Target)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (!IsInGuild(Req)) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotInGuild, TEXT("remetente nao esta na guilda")); }
	if (!HasPermission(Req, EAoaSocialPermission::Disband)) { return FAoaSocialResult::MakeError(EAoaSocialCode::PermissionDenied, TEXT("somente o lider remove relacoes")); }
	const int32 Removed = GuildAllies.RemoveAll([&Target](const FAoaGuildRelation& X) { return X.Name.Equals(Target, ESearchCase::IgnoreCase); })
		+ GuildRivals.RemoveAll([&Target](const FAoaGuildRelation& X) { return X.Name.Equals(Target, ESearchCase::IgnoreCase); })
		+ GuildRelationsPending.RemoveAll([&Target](const FAoaGuildRelation& X) { return X.Name.Equals(Target, ESearchCase::IgnoreCase); });
	if (Removed <= 0) { return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("relacao nao encontrada")); }
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(FString::Printf(TEXT("Relacao com %s removida"), *Target));
}

FAoaGuildRecordWire UAoaSocialComponent::BuildGuildSyncRecord() const
{
	FAoaGuildRecordWire Rec;
	Rec.GuildName = GuildName;
	Rec.Score = 0;
	Rec.Notice.Empty();
	Rec.Mark.SetNumZeroed(32);
	for (int32 i = 0; i < 32 && i < GuildMark.Num(); ++i) { Rec.Mark[i] = GuildMark[i]; }
	Rec.UnionGuild = GuildAllies.Num() > 0 ? GuildAllies[0].Name : FString();
	Rec.RivalGuild = GuildRivals.Num() > 0 ? GuildRivals[0].Name : FString();
	for (const FAoaGuildMember& M : GuildMembers)
	{
		FAoaGuildMemberWire W;
		W.Name = M.Name;
		W.Level = FMath::Max(1, M.Level);
		W.Rank = FMath::Clamp<int32>(static_cast<int32>(M.Rank), 0, 2);
		W.bOnline = M.bOnline;
		if (M.Rank == EAoaGuildRank::Leader && Rec.Master.IsEmpty()) { Rec.Master = M.Name; }
		Rec.Members.Add(MoveTemp(W));
	}
	if (Rec.Master.IsEmpty() && Rec.Members.Num() > 0) { Rec.Master = Rec.Members[0].Name; }
	return Rec;
}

bool UAoaSocialComponent::ApplyGuildSyncRecord(const FAoaGuildRecordWire& Rec)
{
	if (Rec.GuildName.IsEmpty() || Rec.Members.Num() == 0)
	{
		GuildName.Empty();
		GuildMembers.Empty();
		GuildInvites.Empty();
		ClearGuildRelations();
		GuildMark.SetNumZeroed(32);
		BroadcastChanged();
		return true;
	}
	GuildName = Rec.GuildName.Left(20);
	GuildMembers.Empty();
	GuildInvites.Empty();
	for (const FAoaGuildMemberWire& W : Rec.Members)
	{
		if (W.Name.IsEmpty()) { continue; }
		FAoaGuildMember M;
		M.Name = W.Name;
		M.Level = FMath::Max(1, W.Level);
		M.bOnline = W.bOnline;
		M.Rank = static_cast<EAoaGuildRank>(FMath::Clamp(W.Rank, 0, 2));
		if (M.Name.Equals(Rec.Master, ESearchCase::IgnoreCase)) { M.Rank = EAoaGuildRank::Leader; }
		GuildMembers.Add(MoveTemp(M));
		if (GuildMembers.Num() >= MaxGuildMembers) { break; }
	}
	// UE-CP-102: marca 8x8 (Mark[32]) e relacoes (uniao/rival) vindas do servidor
	GuildMark.SetNumZeroed(32);
	for (int32 i = 0; i < 32 && i < Rec.Mark.Num(); ++i) { GuildMark[i] = Rec.Mark[i]; }
	const FString NewUnion = Rec.UnionGuild.Left(20);
	const FString NewRival = Rec.RivalGuild.Left(20);
	if (!SyncedUnionGuild.IsEmpty() && !SyncedUnionGuild.Equals(NewUnion, ESearchCase::IgnoreCase))
	{
		GuildAllies.RemoveAll([this](const FAoaGuildRelation& X) { return X.Name.Equals(SyncedUnionGuild, ESearchCase::IgnoreCase); });
	}
	if (!SyncedRivalGuild.IsEmpty() && !SyncedRivalGuild.Equals(NewRival, ESearchCase::IgnoreCase))
	{
		GuildRivals.RemoveAll([this](const FAoaGuildRelation& X) { return X.Name.Equals(SyncedRivalGuild, ESearchCase::IgnoreCase); });
	}
	// UE-CP-116: UnionGuild/RivalGuild trazem o nome da guilda mestre; nunca adicionar a propria guilda como aliada/rival
	if (!NewUnion.IsEmpty() && !NewUnion.Equals(GuildName, ESearchCase::IgnoreCase) && !IsGuildAlly(NewUnion) && !IsGuildRival(NewUnion))
	{
		FAoaGuildRelation R; R.Name = NewUnion; R.bPending = false; GuildAllies.Add(R);
	}
	if (!NewRival.IsEmpty() && !NewRival.Equals(GuildName, ESearchCase::IgnoreCase) && !IsGuildRival(NewRival) && !IsGuildAlly(NewRival))
	{
		FAoaGuildRelation R; R.Name = NewRival; R.bPending = false; GuildRivals.Add(R);
	}
	SyncedUnionGuild = NewUnion;
	SyncedRivalGuild = NewRival;
	BroadcastChanged();
	return GuildMembers.Num() > 0;
}

// ---------------------------------------------------------------- Ranking
void UAoaSocialComponent::SortRanking()
{
	Ranking.Sort([](const FAoaRankingEntry& A, const FAoaRankingEntry& B)
	{
		if (A.Score != B.Score) { return A.Score > B.Score; }
		if (A.XP != B.XP) { return A.XP > B.XP; }
		if (A.Level != B.Level) { return A.Level > B.Level; }
		return A.Name < B.Name;
	});
	if (Ranking.Num() > MaxRankingEntries) { Ranking.SetNum(MaxRankingEntries); }
	for (int32 i = 0; i < Ranking.Num(); ++i) { Ranking[i].Rank = i + 1; }
}

FAoaSocialResult UAoaSocialComponent::UpdateRankingEntry(const FString& Name, int32 Level, int32 XP, int32 Score)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (Level < 1 || XP < 0 || Score < 0) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("valores de ranking invalidos")); }
	for (FAoaRankingEntry& E : Ranking)
	{
		if (E.Name == Clean) { E.Level = Level; E.XP = XP; E.Score = Score; SortRanking(); BroadcastChanged(); return FAoaSocialResult::MakeOk(TEXT("ranking atualizado")); }
	}
	FAoaRankingEntry E; E.Name = Clean; E.Level = Level; E.XP = XP; E.Score = Score;
	Ranking.Add(E);
	SortRanking();
	BroadcastChanged();
	return FAoaSocialResult::MakeOk(TEXT("entrada adicionada ao ranking"));
}

FAoaSocialResult UAoaSocialComponent::RefreshPlayerRanking(const FString& Name, int32 Level, int32 XP)
{
	FString Clean; if (!NormalizeName(Name, Clean)) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidName, TEXT("nome invalido")); }
	if (Level < 1 || XP < 0) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("valores de ranking invalidos")); }
	for (FAoaRankingEntry& E : Ranking)
	{
		if (E.Name == Clean) { E.Level = Level; E.XP = XP; SortRanking(); BroadcastChanged(); return FAoaSocialResult::MakeOk(TEXT("ranking atualizado")); }
	}
	return UpdateRankingEntry(Clean, Level, XP, 0);
}

FAoaSocialResult UAoaSocialComponent::AddRankingScore(const FString& Name, int32 DeltaScore)
{
	if (DeltaScore < 0) { return FAoaSocialResult::MakeError(EAoaSocialCode::InvalidRequest, TEXT("delta de score invalido")); }
	for (FAoaRankingEntry& E : Ranking)
	{
		if (E.Name == Name) { E.Score += DeltaScore; SortRanking(); BroadcastChanged(); return FAoaSocialResult::MakeOk(TEXT("score atualizado")); }
	}
	return FAoaSocialResult::MakeError(EAoaSocialCode::NotFound, TEXT("entrada de ranking nao encontrada"));
}

int32 UAoaSocialComponent::GetRankingPosition(const FString& Name) const
{
	for (const FAoaRankingEntry& E : Ranking) { if (E.Name == Name) { return E.Rank; } }
	return 0;
}

FAoaSocialBackup UAoaSocialComponent::BackupState() const
{
	FAoaSocialBackup B;
	B.PlayerName = PlayerName;
	B.ChatLog = ChatLog;
	B.NextSeq = NextSeq;
	B.Unread.SetNum(static_cast<int32>(EAoaChatChannel::Count));
	for (int32 i = 0; i < B.Unread.Num(); ++i) { B.Unread[i] = Unread[i]; }
	for (const FString& N : IgnoredPlayers) { B.IgnoredPlayers.Add(N); }
	B.Friends = Friends;
	B.PartyLeader = PartyLeader;
	B.PartyMembers = PartyMembers;
	B.PartyInvites = PartyInvites;
	B.GuildName = GuildName;
	B.GuildMembers = GuildMembers;
	B.GuildInvites = GuildInvites;
	B.GuildAllies = GuildAllies;
	B.GuildRivals = GuildRivals;
	B.GuildRelationsPending = GuildRelationsPending;
	B.GuildMark = GuildMark;
	B.Ranking = Ranking;
	return B;
}

bool UAoaSocialComponent::RestoreState(const FAoaSocialBackup& In, FString& OutWhy)
{
	if (In.PartyMembers.Num() > MaxPartyMembers) { OutWhy = TEXT("grupo acima do limite"); return false; }
	if (In.Friends.Num() > MaxFriends) { OutWhy = TEXT("amigos acima do limite"); return false; }
	if (In.GuildMembers.Num() > MaxGuildMembers) { OutWhy = TEXT("guilda acima do limite"); return false; }
	auto ValidName = [](const FString& N) { FString Tmp; return NormalizeName(N, Tmp) && Tmp == N; };
	if (!ValidName(In.PlayerName)) { OutWhy = TEXT("nome do jogador invalido"); return false; }
	TSet<FString> Seen;
	for (const FAoaSocialMember& M : In.PartyMembers) { if (!ValidName(M.Name) || M.Level < 1 || Seen.Contains(M.Name)) { OutWhy = TEXT("membro de grupo invalido"); return false; } Seen.Add(M.Name); }
	if (In.PartyMembers.Num() > 0 && !Seen.Contains(In.PartyLeader)) { OutWhy = TEXT("lider de grupo invalido"); return false; }
	Seen.Reset();
	for (const FAoaSocialMember& M : In.Friends) { if (!ValidName(M.Name) || M.Level < 1 || Seen.Contains(M.Name)) { OutWhy = TEXT("amigo invalido"); return false; } Seen.Add(M.Name); }
	Seen.Reset();
	for (const FAoaGuildMember& M : In.GuildMembers) { if (!ValidName(M.Name) || M.Level < 1 || Seen.Contains(M.Name) || (int32)M.Rank < 0 || (int32)M.Rank > 2) { OutWhy = TEXT("membro de guilda invalido"); return false; } Seen.Add(M.Name); }
	if (In.GuildMembers.Num() > 0 && In.GuildName.IsEmpty()) { OutWhy = TEXT("guilda sem nome"); return false; }
	auto ValidRelations = [&ValidName](const TArray<FAoaGuildRelation>& Arr, const TCHAR* Label, int32 MaxN) -> bool
	{
		if (Arr.Num() > MaxN) { return false; }
		TSet<FString> SeenR;
		for (const FAoaGuildRelation& R : Arr)
		{
			if (!ValidName(R.Name) || R.Members < 0 || SeenR.Contains(R.Name)) { return false; }
			SeenR.Add(R.Name);
		}
		return true;
	};
	if (!ValidRelations(In.GuildAllies, TEXT("aliados"), MaxGuildAllies) || !ValidRelations(In.GuildRivals, TEXT("rivais"), MaxGuildRivals) || !ValidRelations(In.GuildRelationsPending, TEXT("pendentes"), MaxGuildAllies))
	{
		OutWhy = TEXT("relacao de guilda invalida"); return false;
	}
	for (const FAoaGuildRelation& A : In.GuildAllies)
	{
		for (const FAoaGuildRelation& R : In.GuildRivals) { if (A.Name.Equals(R.Name, ESearchCase::IgnoreCase)) { OutWhy = TEXT("guilda aliada e rival ao mesmo tempo"); return false; } }
	}
	for (const FAoaChatMessage& M : In.ChatLog) { if ((int32)M.Channel < 0 || (int32)M.Channel >= (int32)EAoaChatChannel::Count || M.Text.IsEmpty() || M.Sender.IsEmpty()) { OutWhy = TEXT("mensagem de chat invalida"); return false; } }
	for (const FAoaRankingEntry& E : In.Ranking) { if (!ValidName(E.Name) || E.Level < 1 || E.XP < 0 || E.Score < 0) { OutWhy = TEXT("ranking invalido"); return false; } }

	PlayerName = In.PlayerName;
	ChatLog = In.ChatLog;
	while (ChatLog.Num() > MaxChatEntries) { ChatLog.RemoveAt(0, 1, EAllowShrinking::No); }
	NextSeq = FMath::Max<int64>(1, In.NextSeq);
	for (int32 i = 0; i < static_cast<int32>(EAoaChatChannel::Count); ++i) { Unread[i] = In.Unread.IsValidIndex(i) ? FMath::Max(0, In.Unread[i]) : 0; }
	IgnoredPlayers.Reset();
	for (const FString& N : In.IgnoredPlayers) { if (ValidName(N)) { IgnoredPlayers.Add(N); } }
	Friends = In.Friends;
	PartyLeader = In.PartyMembers.Num() > 0 ? In.PartyLeader : FString();
	PartyMembers = In.PartyMembers;
	PartyInvites = In.PartyInvites;
	GuildName = In.GuildMembers.Num() > 0 ? In.GuildName : FString();
	GuildMembers = In.GuildMembers;
	GuildInvites = In.GuildInvites;
	ClearGuildRelations();
	GuildMark.SetNumZeroed(32);
	if (GuildMembers.Num() > 0)
	{
		GuildAllies = In.GuildAllies;
		GuildRivals = In.GuildRivals;
		GuildRelationsPending = In.GuildRelationsPending;
		for (int32 i = 0; i < 32 && i < In.GuildMark.Num(); ++i) { GuildMark[i] = In.GuildMark[i]; }
	}
	Ranking = In.Ranking;
	SortRanking();
	BroadcastChanged();
	return true;
}

FString UAoaSocialComponent::FormatRanking(int32 MaxEntries) const
{
	if (Ranking.Num() == 0) { return TEXT("Sem ranking"); }
	const int32 Count = MaxEntries > 0 ? FMath::Min(MaxEntries, Ranking.Num()) : Ranking.Num();
	FString Out;
	for (int32 i = 0; i < Count; ++i)
	{
		const FAoaRankingEntry& E = Ranking[i];
		Out += (Out.IsEmpty() ? FString() : TEXT("\n")) + FString::Printf(TEXT("%d. %s  Nv%d  XP%d  SC%d"), E.Rank, *E.Name, E.Level, E.XP, E.Score);
	}
	return Out;
}
