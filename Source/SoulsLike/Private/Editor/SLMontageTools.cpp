// Fill out your copyright notice in the Description page of Project Settings.

#include "Editor/SLMontageTools.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/SLAnimNotify_GameplayEvent.h"
#include "Animation/SLAnimNotifyState_WeaponTrace.h"
#include "AnimNotifyState_MotionWarping.h"
#include "RootMotionModifier.h"
#include "GameplayTagsManager.h"

float USLMontageTools::RefreshMontageLength(UAnimMontage* Montage)
{
#if WITH_EDITOR
	if (!Montage) return 0.f;
	Montage->Modify();
	const float Length = Montage->CalculateSequenceLength();
	static_cast<UAnimCompositeBase*>(Montage)->SetCompositeLength(Length);
	Montage->UpdateLinkableElements();
	Montage->MarkPackageDirty();
	return Length;
#else
	return 0.f;
#endif
}

bool USLMontageTools::AppendSection(UAnimMontage* Montage, UAnimSequenceBase* Animation, FName SectionName, FName NextSection)
{
#if WITH_EDITOR
	if (!Montage || !Animation || Montage->SlotAnimTracks.IsEmpty() || Montage->IsValidSectionName(SectionName)) return false;
	Montage->Modify();

	FAnimTrack& Track = Montage->SlotAnimTracks[0].AnimTrack;
	const float Start = Track.GetLength();
	FAnimSegment Segment;
	Segment.SetAnimReference(Animation, /*bInitialize*/ true);
	Segment.StartPos = Start;
	Track.AnimSegments.Add(Segment);
	RefreshMontageLength(Montage);

	const int32 Index = Montage->AddAnimCompositeSection(SectionName, Start);
	if (Index == INDEX_NONE) return false;
	Montage->GetAnimCompositeSection(Index).NextSectionName = NextSection;
	Montage->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

bool USLMontageTools::RemoveLastSection(UAnimMontage* Montage, FName SectionName)
{
#if WITH_EDITOR
	if (!Montage || Montage->SlotAnimTracks.IsEmpty() || Montage->CompositeSections.IsEmpty()) return false;
	if (Montage->CompositeSections.Last().SectionName != SectionName) return false;   // yalnızca sondaki
	FAnimTrack& Track = Montage->SlotAnimTracks[0].AnimTrack;
	if (Track.AnimSegments.IsEmpty()) return false;
	const float Start = Montage->CompositeSections.Last().GetTime();
	if (!FMath::IsNearlyEqual(Track.AnimSegments.Last().StartPos, Start, 0.01f)) return false;

	Montage->Modify();
	Track.AnimSegments.Pop();
	Montage->CompositeSections.Pop();
	RefreshMontageLength(Montage);
	Montage->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

FString USLMontageTools::DescribeSections(const UAnimMontage* Montage)
{
	if (!Montage) return FString();
	TArray<FString> Parts;
	for (const FCompositeSection& Section : Montage->CompositeSections)
	{
		Parts.Add(FString::Printf(TEXT("%s@%.2f->%s"), *Section.SectionName.ToString(), Section.GetTime(),
			*Section.NextSectionName.ToString()));
	}
	return FString::Join(Parts, TEXT(", "));
}

namespace SLMontageToolsHelpers
{
#if WITH_EDITOR
	FAnimNotifyEvent& AddMontageNotifyEvent(UAnimMontage* Target, float Time)
	{
		if (Target->AnimNotifyTracks.IsEmpty()) Target->AnimNotifyTracks.Add(FAnimNotifyTrack(TEXT("1"), FLinearColor::White));
		FAnimNotifyEvent& Event = Target->Notifies.AddDefaulted_GetRef();
		Event.Link(Target, Time);
		Event.TriggerTimeOffset = GetTriggerTimeOffsetForType(Target->CalculateOffsetForNotify(Time));
		Event.TrackIndex = 0;
		return Event;
	}
#endif
}

FString USLMontageTools::DescribeNotifies(const UAnimSequenceBase* Animation)
{
	if (!Animation) return FString();
	TArray<FString> Parts;
	for (const FAnimNotifyEvent& Notify : Animation->Notifies)
	{
		const UObject* Object = Notify.NotifyStateClass ? static_cast<const UObject*>(Notify.NotifyStateClass) : Notify.Notify;
		FString Extra;
		if (const USLAnimNotify_GameplayEvent* Event = Cast<USLAnimNotify_GameplayEvent>(Notify.Notify))
		{
			Extra = Event->EventTag.ToString();
		}
		Parts.Add(FString::Printf(TEXT("%s(%s)@%.3f+%.3f"), Object ? *Object->GetClass()->GetName() : *Notify.NotifyName.ToString(),
			*Extra, Notify.GetTime(), Notify.GetDuration()));
	}
	return FString::Join(Parts, TEXT(", "));
}

bool USLMontageTools::AddNotifyStateCopy(UAnimMontage* Target, const UAnimMontage* Source, TSubclassOf<UAnimNotifyState> StateClass,
	float Start, float Duration)
{
#if WITH_EDITOR
	if (!Target || !Source || !StateClass || Duration <= 0.f) return false;
	const UAnimNotifyState* Template = nullptr;
	for (const FAnimNotifyEvent& Notify : Source->Notifies)
	{
		if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA(StateClass))
		{
			Template = Notify.NotifyStateClass;
			break;
		}
	}
	if (!Template) return false;

	Target->Modify();
	FAnimNotifyEvent& Event = SLMontageToolsHelpers::AddMontageNotifyEvent(Target, Start);
	Event.NotifyStateClass = DuplicateObject<UAnimNotifyState>(Template, Target);
	Event.NotifyName = FName(*Template->GetNotifyName());
	Event.SetDuration(Duration);
	Event.EndLink.Link(Target, Start + Duration);
	Target->RefreshCacheData();
	Target->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

bool USLMontageTools::SetNotifyStateWindow(UAnimMontage* Target, TSubclassOf<UAnimNotifyState> StateClass, float Start, float Duration)
{
#if WITH_EDITOR
	if (!Target || !StateClass || Duration <= 0.f) return false;
	for (FAnimNotifyEvent& Event : Target->Notifies)
	{
		if (!Event.NotifyStateClass || !Event.NotifyStateClass->IsA(StateClass)) continue;
		Target->Modify();
		Event.Link(Target, Start);
		Event.TriggerTimeOffset = GetTriggerTimeOffsetForType(Target->CalculateOffsetForNotify(Start));
		Event.SetDuration(Duration);
		Event.EndLink.Link(Target, Start + Duration);
		Target->RefreshCacheData();
		Target->MarkPackageDirty();
		return true;
	}
	return false;
#else
	return false;
#endif
}

bool USLMontageTools::AddGameplayEventNotify(UAnimMontage* Target, FName EventTagName, float Time)
{
#if WITH_EDITOR
	const FGameplayTag Tag = UGameplayTagsManager::Get().RequestGameplayTag(EventTagName, /*ErrorIfNotFound*/ false);
	if (!Target || !Tag.IsValid()) return false;

	Target->Modify();
	FAnimNotifyEvent& Event = SLMontageToolsHelpers::AddMontageNotifyEvent(Target, Time);
	USLAnimNotify_GameplayEvent* Notify = NewObject<USLAnimNotify_GameplayEvent>(Target, NAME_None, RF_Transactional);
	Notify->EventTag = Tag;
	Event.Notify = Notify;
	Event.NotifyName = FName(*Notify->GetNotifyName());
	Target->RefreshCacheData();
	Target->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

int32 USLMontageTools::SplitWarpAtSwings(UAnimMontage* Target)
{
#if WITH_EDITOR
	if (!Target) return 0;
	constexpr float Slack = 0.02f;
	constexpr float MinPiece = 0.03f;

	struct FSwing { float Start; float End; };
	TArray<FSwing> Swings;
	for (const FAnimNotifyEvent& Event : Target->Notifies)
	{
		if (Event.NotifyStateClass && Event.NotifyStateClass->IsA<USLAnimNotifyState_WeaponTrace>())
		{
			Swings.Add({ Event.GetTriggerTime(), Event.GetTriggerTime() + Event.GetDuration() });
		}
	}
	Swings.Sort([](const FSwing& A, const FSwing& B) { return A.Start < B.Start; });

	struct FPiece { const UAnimNotifyState* Template; float Start; float End; };
	TArray<FPiece> NewPieces;
	TArray<TPair<int32, float>> NewEnds;   // kısaltılacak pencere indeksi ve yeni bitişi
	for (int32 Index = 0; Index < Target->Notifies.Num(); ++Index)
	{
		const FAnimNotifyEvent& Event = Target->Notifies[Index];
		const UAnimNotifyState_MotionWarping* Warp = Cast<UAnimNotifyState_MotionWarping>(Event.NotifyStateClass);
		const URootMotionModifier_Warp* Modifier = Warp ? Cast<URootMotionModifier_Warp>(Warp->RootMotionModifier) : nullptr;
		if (!Modifier || !Modifier->bWarpTranslation) continue;
		const float WarpStart = Event.GetTriggerTime();
		const float WarpEnd = WarpStart + Event.GetDuration();
		const bool bCoversWholeSwing = Swings.ContainsByPredicate([&](const FSwing& Swing)
		{
			return WarpStart + Slack < Swing.Start && Swing.End + Slack < WarpEnd;
		});
		if (!bCoversWholeSwing) continue;

		// Pencerenin içinde başlayan her kesiş bir kesme noktasıdır
		TArray<FSwing> Inside = Swings.FilterByPredicate([&](const FSwing& Swing)
		{
			return WarpStart + Slack < Swing.Start && Swing.Start + Slack < WarpEnd;
		});
		NewEnds.Add({ Index, Inside[0].Start });
		for (int32 Cut = 0; Cut < Inside.Num(); ++Cut)
		{
			const float PieceStart = Inside[Cut].End;
			const float PieceEnd = Inside.IsValidIndex(Cut + 1) ? Inside[Cut + 1].Start : WarpEnd;
			if (PieceEnd - PieceStart >= MinPiece) NewPieces.Add({ Warp, PieceStart, PieceEnd });
		}
	}
	if (NewEnds.IsEmpty()) return 0;

	Target->Modify();
	for (const TPair<int32, float>& NewEnd : NewEnds)
	{
		FAnimNotifyEvent& Event = Target->Notifies[NewEnd.Key];
		Event.SetDuration(NewEnd.Value - Event.GetTriggerTime());
		Event.EndLink.Link(Target, NewEnd.Value);
	}
	for (const FPiece& Piece : NewPieces)
	{
		FAnimNotifyEvent& Event = SLMontageToolsHelpers::AddMontageNotifyEvent(Target, Piece.Start);
		Event.NotifyStateClass = DuplicateObject<UAnimNotifyState>(Piece.Template, Target);
		Event.NotifyName = FName(*Piece.Template->GetNotifyName());
		Event.SetDuration(Piece.End - Piece.Start);
		Event.EndLink.Link(Target, Piece.End);
	}
	Target->RefreshCacheData();
	Target->MarkPackageDirty();
	return NewPieces.Num();
#else
	return 0;
#endif
}

bool USLMontageTools::TrimFirstSegmentStart(UAnimMontage* Target, float AnimStart)
{
#if WITH_EDITOR
	if (!Target || Target->SlotAnimTracks.IsEmpty() || Target->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty()) return false;
	FAnimSegment& Segment = Target->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
	if (AnimStart < 0.f || AnimStart >= Segment.AnimEndTime) return false;
	Target->Modify();
	Segment.AnimStartTime = AnimStart;
	Segment.StartPos = 0.f;
	// Sonraki parçalar araya boşluk kalmadan kaysın
	float Pos = Segment.GetEndPos();
	for (int32 Index = 1; Index < Target->SlotAnimTracks[0].AnimTrack.AnimSegments.Num(); ++Index)
	{
		FAnimSegment& Next = Target->SlotAnimTracks[0].AnimTrack.AnimSegments[Index];
		Next.StartPos = Pos;
		Pos = Next.GetEndPos();
	}
	RefreshMontageLength(Target);
	return true;
#else
	return false;
#endif
}
