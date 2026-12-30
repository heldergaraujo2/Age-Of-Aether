#include "Animation/AoaDragonBlendAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeBase.h"
#include "AnimationRuntime.h"

void FAoaDragonBlendAnimInstanceProxy::RequestPlay(UAnimSequence* NewSeq, bool bLoop, float InBlendTime, bool bRestart)
{
	if (!NewSeq) { return; }
	// mesmo clipe em loop e sem restart: nao reinicia (mantem a transicao atual, se houver)
	if (NewSeq == CurrentSequence && bLoop && CurrentLoop && !bRestart) { return; }

	if (CurrentSequence && bHasPose && InBlendTime > 0.f)
	{
		// guarda a pose/clipe atual como anterior para o crossfade suave
		PreviousSequence = CurrentSequence;
		PreviousTime = CurrentTime;
		PreviousLoop = CurrentLoop;
		BlendDuration = InBlendTime;
		BlendElapsed = 0.f;
	}
	else
	{
		PreviousSequence = nullptr;
		BlendDuration = 0.f;
		BlendElapsed = 0.f;
	}
	CurrentSequence = NewSeq;
	CurrentTime = 0.f;
	CurrentLoop = bLoop;
	bPlaying = true;
	bHasPose = true;
}

void FAoaDragonBlendAnimInstanceProxy::RequestStop()
{
	CurrentSequence = nullptr;
	PreviousSequence = nullptr;
	CurrentTime = 0.f;
	PreviousTime = 0.f;
	BlendDuration = 0.f;
	BlendElapsed = 0.f;
	bHasPose = false;
	bPlaying = false;
}

void FAoaDragonBlendAnimInstanceProxy::UpdateAnimationNode(const FAnimationUpdateContext& InContext)
{
	UpdateCounter.Increment();
	const float Dt = InContext.GetDeltaTime();
	if (!bPlaying) { return; }

	if (CurrentSequence)
	{
		// SingleNode aplica PlayRate * Sequence->RateScale; manter a mesma velocidade dos clipes originais
		const float Rate = PlayRate * CurrentSequence->RateScale;
		CurrentTime += Dt * Rate;
		const float Len = CurrentSequence->GetPlayLength();
		if (Len > 0.f)
		{
			if (CurrentLoop) { CurrentTime = FMath::Fmod(CurrentTime, Len); }
			else if (CurrentTime > Len) { CurrentTime = Len; }
		}
	}
	if (PreviousSequence && BlendElapsed < BlendDuration)
	{
		const float RateP = PlayRate * PreviousSequence->RateScale;
		PreviousTime += Dt * RateP;
		const float LenP = PreviousSequence->GetPlayLength();
		if (LenP > 0.f)
		{
			if (PreviousLoop) { PreviousTime = FMath::Fmod(PreviousTime, LenP); }
			else if (PreviousTime > LenP) { PreviousTime = LenP; }
		}
		BlendElapsed = FMath::Min(BlendElapsed + Dt, BlendDuration);
		if (BlendElapsed >= BlendDuration) { PreviousSequence = nullptr; }
	}
}

bool FAoaDragonBlendAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	if (!CurrentSequence) { Output.ResetToRefPose(); return true; }
	const FAnimExtractContext CurExtract(static_cast<double>(CurrentTime), false, DeltaTimeRecord, CurrentLoop);
	if (!PreviousSequence || BlendDuration <= KINDA_SMALL_NUMBER || BlendElapsed >= BlendDuration)
	{
		FAnimationPoseData OutData(Output);
		CurrentSequence->GetAnimationPose(OutData, CurExtract);
		return true;
	}

	const float RawAlpha = FMath::Clamp(BlendElapsed / BlendDuration, 0.f, 1.f);
	const float Alpha = RawAlpha * RawAlpha * (3.f - 2.f * RawAlpha); // smoothstep (transicao suave)
	FCompactPose SrcPoses[2];
	FBlendedCurve SrcCurves[2];
	UE::Anim::FStackAttributeContainer SrcAttrs[2];
	for (int32 i = 0; i < 2; ++i)
	{
		SrcPoses[i].SetBoneContainer(&Output.Pose.GetBoneContainer());
		SrcCurves[i].InitFrom(Output.Curve);
	}
	const FAnimExtractContext PrevExtract(static_cast<double>(PreviousTime), false, DeltaTimeRecord, PreviousLoop);
	FAnimationPoseData PrevData(SrcPoses[0], SrcCurves[0], SrcAttrs[0]);
	PreviousSequence->GetAnimationPose(PrevData, PrevExtract);
	FAnimationPoseData CurData(SrcPoses[1], SrcCurves[1], SrcAttrs[1]);
	CurrentSequence->GetAnimationPose(CurData, CurExtract);

	const UE::Anim::FStackAttributeContainer* AttrPtrs[2] = { &SrcAttrs[0], &SrcAttrs[1] };
	const float Weights[2] = { 1.f - Alpha, Alpha };
	FAnimationPoseData OutData(Output);
	FAnimationRuntime::BlendPosesTogether(
		TConstArrayView<FCompactPose>(SrcPoses, 2),
		TConstArrayView<FBlendedCurve>(SrcCurves, 2),
		TConstArrayView<const UE::Anim::FStackAttributeContainer*>(AttrPtrs, 2),
		TConstArrayView<float>(Weights, 2),
		OutData);
	return true;
}

FAnimInstanceProxy* UAoaDragonBlendAnimInstance::CreateAnimInstanceProxy()
{
	return new FAoaDragonBlendAnimInstanceProxy(this);
}

void UAoaDragonBlendAnimInstance::PlayDragonSequence(UAnimSequence* Sequence, bool bLoop, float BlendTime, bool bRestart)
{
	if (!Sequence) { return; }
	FAoaDragonBlendAnimInstanceProxy& Proxy = GetProxyOnGameThread<FAoaDragonBlendAnimInstanceProxy>();
	Proxy.RequestPlay(Sequence, bLoop, BlendTime, bRestart);
	RefCurrent = Sequence;
	RefPrevious = Proxy.PreviousSequence;
}

void UAoaDragonBlendAnimInstance::StopDragonSequence()
{
	GetProxyOnGameThread<FAoaDragonBlendAnimInstanceProxy>().RequestStop();
	RefCurrent = nullptr;
	RefPrevious = nullptr;
}

bool UAoaDragonBlendAnimInstance::IsBlending() const
{
	return const_cast<UAoaDragonBlendAnimInstance*>(this)->GetProxyOnGameThread<FAoaDragonBlendAnimInstanceProxy>().IsBlending();
}

float UAoaDragonBlendAnimInstance::GetBlendAlpha() const
{
	return const_cast<UAoaDragonBlendAnimInstance*>(this)->GetProxyOnGameThread<FAoaDragonBlendAnimInstanceProxy>().GetBlendAlpha();
}

float UAoaDragonBlendAnimInstance::GetBlendDuration() const
{
	return const_cast<UAoaDragonBlendAnimInstance*>(this)->GetProxyOnGameThread<FAoaDragonBlendAnimInstanceProxy>().GetBlendDuration();
}

float UAoaDragonBlendAnimInstance::GetCurrentTime() const
{
	return const_cast<UAoaDragonBlendAnimInstance*>(this)->GetProxyOnGameThread<FAoaDragonBlendAnimInstanceProxy>().CurrentTime;
}

FString UAoaDragonBlendAnimInstance::GetCurrentClipName() const
{
	return RefCurrent ? RefCurrent->GetName() : FString(TEXT("none"));
}
