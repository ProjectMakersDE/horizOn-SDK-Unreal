// Copyright (c) 2026 ProjectMakers. Licensed under the MIT License.

#include "Models/HorizonLeaderboardPeriod.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace
{
	/** Optional integer field; Fallback when missing, null or not a number. */
	int64 OptionalInteger(const TSharedPtr<FJsonObject>& Json, const TCHAR* Field, int64 Fallback)
	{
		double Number = 0.0;
		return Json->TryGetNumberField(Field, Number) ? static_cast<int64>(Number) : Fallback;
	}

	/** Optional string field; empty when missing or null. */
	FString OptionalString(const TSharedPtr<FJsonObject>& Json, const TCHAR* Field)
	{
		FString Value;
		Json->TryGetStringField(Field, Value);
		return Value;
	}

	TArray<FHorizonLeaderboardRewardValue> ParseValues(const TSharedPtr<FJsonObject>& Json, const TCHAR* Field)
	{
		TArray<FHorizonLeaderboardRewardValue> Values;
		const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
		if (!Json->TryGetArrayField(Field, Entries) || !Entries)
		{
			return Values;
		}
		for (const TSharedPtr<FJsonValue>& Entry : *Entries)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Entry.IsValid() || !Entry->TryGetObject(Object) || !Object || !(*Object).IsValid())
			{
				continue;
			}
			FHorizonLeaderboardRewardValue Value;
			if (!(*Object)->TryGetStringField(TEXT("key"), Value.Key))
			{
				continue;
			}
			Value.Amount = OptionalInteger(*Object, TEXT("amount"), 0);
			Values.Add(Value);
		}
		return Values;
	}

	TArray<FHorizonLeaderboardRewardTier> ParseTiers(const TSharedPtr<FJsonObject>& Json, const TCHAR* Field)
	{
		TArray<FHorizonLeaderboardRewardTier> Tiers;
		const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
		if (!Json->TryGetArrayField(Field, Entries) || !Entries)
		{
			return Tiers;
		}
		for (const TSharedPtr<FJsonValue>& Entry : *Entries)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			if (!Entry.IsValid() || !Entry->TryGetObject(Object) || !Object || !(*Object).IsValid())
			{
				continue;
			}
			FHorizonLeaderboardRewardTier Tier;
			Tier.From = static_cast<int32>(OptionalInteger(*Object, TEXT("from"), 0));
			Tier.To = static_cast<int32>(OptionalInteger(*Object, TEXT("to"), 0));
			Tier.Values = ParseValues(*Object, TEXT("values"));
			Tiers.Add(Tier);
		}
		return Tiers;
	}

	EHorizonLeaderboardRewardState ParseRewardState(const FString& Name)
	{
		if (Name == TEXT("NONE")) return EHorizonLeaderboardRewardState::None;
		if (Name == TEXT("PENDING")) return EHorizonLeaderboardRewardState::Pending;
		if (Name == TEXT("AVAILABLE")) return EHorizonLeaderboardRewardState::Available;
		if (Name == TEXT("CLAIMED")) return EHorizonLeaderboardRewardState::Claimed;
		return EHorizonLeaderboardRewardState::Unknown;
	}
}

FHorizonLeaderboardPeriodWindow FHorizonLeaderboardPeriodWindow::FromJson(const TSharedPtr<FJsonObject>& JsonObject)
{
	FHorizonLeaderboardPeriodWindow Window;
	if (!JsonObject.IsValid())
	{
		return Window;
	}
	Window.bPresent = true;
	Window.Start = OptionalString(JsonObject, TEXT("start"));
	Window.End = OptionalString(JsonObject, TEXT("end"));
	Window.FinalAt = OptionalString(JsonObject, TEXT("finalAt"));
	JsonObject->TryGetBoolField(TEXT("standingsFinal"), Window.bStandingsFinal);
	return Window;
}

FHorizonLeaderboardPeriodWindow FHorizonLeaderboardPeriodWindow::FromField(const TSharedPtr<FJsonObject>& Parent, const TCHAR* FieldName)
{
	const TSharedPtr<FJsonObject>* Object = nullptr;
	if (!Parent.IsValid() || !Parent->TryGetObjectField(FieldName, Object) || !Object)
	{
		return FHorizonLeaderboardPeriodWindow();
	}
	return FromJson(*Object);
}

FHorizonLeaderboardBoardPeriod FHorizonLeaderboardBoardPeriod::FromJson(const TSharedPtr<FJsonObject>& JsonObject)
{
	FHorizonLeaderboardBoardPeriod Period;
	if (!JsonObject.IsValid())
	{
		return Period;
	}
	Period.bPresent = true;
	Period.Type = OptionalString(JsonObject, TEXT("type"));
	Period.Weekday = static_cast<int32>(OptionalInteger(JsonObject, TEXT("weekday"), -1));
	Period.MonthDay = static_cast<int32>(OptionalInteger(JsonObject, TEXT("monthDay"), -1));
	Period.Hour = static_cast<int32>(OptionalInteger(JsonObject, TEXT("hour"), -1));
	Period.Current = FHorizonLeaderboardPeriodWindow::FromField(JsonObject, TEXT("current"));
	Period.Previous = FHorizonLeaderboardPeriodWindow::FromField(JsonObject, TEXT("previous"));
	Period.Rewards = ParseTiers(JsonObject, TEXT("rewards"));
	Period.PreviousRewards = ParseTiers(JsonObject, TEXT("previousRewards"));
	Period.NextRewards = ParseTiers(JsonObject, TEXT("nextRewards"));
	Period.TieRule = OptionalString(JsonObject, TEXT("tieRule"));
	return Period;
}

bool FHorizonLeaderboardRewardStatus::TryFromJson(const TSharedPtr<FJsonObject>& JsonObject, FHorizonLeaderboardRewardStatus& Out)
{
	FHorizonLeaderboardRewardStatus Status;
	if (!JsonObject.IsValid() || !JsonObject->TryGetStringField(TEXT("status"), Status.StatusName))
	{
		return false;
	}
	Status.Status = ParseRewardState(Status.StatusName);
	Status.Period = FHorizonLeaderboardPeriodWindow::FromField(JsonObject, TEXT("period"));
	Status.Rank = OptionalInteger(JsonObject, TEXT("rank"), 0);
	Status.Values = ParseValues(JsonObject, TEXT("values"));
	Status.FinalAt = OptionalString(JsonObject, TEXT("finalAt"));
	Status.ClaimableUntil = OptionalString(JsonObject, TEXT("claimableUntil"));
	Status.ClaimedAt = OptionalString(JsonObject, TEXT("claimedAt"));
	Out = Status;
	return true;
}

bool FHorizonLeaderboardRewardStatus::TryFromClaimJson(const TSharedPtr<FJsonObject>& JsonObject, FHorizonLeaderboardRewardStatus& OutReward, bool& bOutAlreadyClaimed)
{
	const TSharedPtr<FJsonObject>* Reward = nullptr;
	if (!JsonObject.IsValid() || !JsonObject->TryGetObjectField(TEXT("reward"), Reward) || !Reward
		|| !TryFromJson(*Reward, OutReward))
	{
		return false;
	}
	bOutAlreadyClaimed = false;
	JsonObject->TryGetBoolField(TEXT("alreadyClaimed"), bOutAlreadyClaimed);
	return true;
}

FHorizonLeaderboardPeriodResult FHorizonLeaderboardPeriodResult::FromJson(const TSharedPtr<FJsonObject>& JsonObject)
{
	FHorizonLeaderboardPeriodResult Result;
	if (!JsonObject.IsValid())
	{
		return Result;
	}
	Result.bPresent = true;
	Result.StartValue = OptionalInteger(JsonObject, TEXT("startValue"), 0);
	Result.Total = OptionalInteger(JsonObject, TEXT("total"), 0);
	Result.Participants = OptionalInteger(JsonObject, TEXT("participants"), 0);
	JsonObject->TryGetNumberField(TEXT("average"), Result.Average);
	Result.Highest = OptionalInteger(JsonObject, TEXT("highest"), 0);
	Result.DurationSeconds = OptionalInteger(JsonObject, TEXT("durationSeconds"), 0);
	Result.GoalAt = OptionalString(JsonObject, TEXT("goalAt"));
	Result.ElapsedSeconds = OptionalInteger(JsonObject, TEXT("elapsedSeconds"), 0);
	double Next = 0.0;
	Result.bHasNextValue = JsonObject->TryGetNumberField(TEXT("nextValue"), Next);
	Result.NextValue = static_cast<int64>(Next);
	Result.Error = OptionalString(JsonObject, TEXT("error"));
	return Result;
}
