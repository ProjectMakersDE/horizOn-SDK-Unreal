// Compiles the production leaderboard period models (Public/Models/HorizonLeaderboardPeriod.h,
// Private/Models/HorizonLeaderboardPeriod.cpp and the board model) against the same in-memory UE
// boundary as ValidatedActionsModelParseTest.cpp and checks the TASK-1168 parsing: the period
// window of reads, the board schedule with reward tiers, the reward status and the claim answer.
// It does not replace UnrealBuildTool validation.

#include <cstdint>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

// ---- UE boundary ---------------------------------------------------------------------------

#define USTRUCT(...)
#define UENUM(...)
#define UMETA(...)
#define UPROPERTY(...)
#define GENERATED_BODY()
#define HORIZONSDK_API
#define TEXT(Value) Value

using TCHAR = char;
using uint8 = std::uint8_t;
using int32 = std::int32_t;
using int64 = std::int64_t;

namespace ESearchCase
{
	enum Type { CaseSensitive, IgnoreCase };
}

struct FString : std::string
{
	using std::string::string;
	FString() = default;
	FString(const std::string& Value) : std::string(Value) {}
	bool IsEmpty() const { return empty(); }
	FString TrimStartAndEnd() const
	{
		const std::size_t First = find_first_not_of(" \t\r\n");
		if (First == std::string::npos)
		{
			return FString();
		}
		const std::size_t Last = find_last_not_of(" \t\r\n");
		return FString(substr(First, Last - First + 1));
	}
	bool Equals(const FString& Other, ESearchCase::Type) const { return *this == Other; }
};

template <typename T>
struct TArray : std::vector<T>
{
	using std::vector<T>::vector;
	int32 Num() const { return static_cast<int32>(this->size()); }
	void Add(const T& Value) { this->push_back(Value); }
};

template <typename T>
struct TSharedPtr : std::shared_ptr<T>
{
	using std::shared_ptr<T>::shared_ptr;
	TSharedPtr(const std::shared_ptr<T>& Value) : std::shared_ptr<T>(Value) {}
	bool IsValid() const { return this->get() != nullptr; }
};

class FJsonObject;

/** One JSON value: string, number, bool, object, array or null. */
class FJsonValue
{
public:
	enum class EKind { Null, String, Number, Bool, Object, Array };
	EKind Kind = EKind::Null;
	FString String;
	double Number = 0.0;
	bool bBool = false;
	TSharedPtr<FJsonObject> Object;
	TArray<TSharedPtr<FJsonValue>> Array;

	bool TryGetObject(const TSharedPtr<FJsonObject>*& Out) const
	{
		if (Kind != EKind::Object)
		{
			return false;
		}
		Out = &Object;
		return true;
	}
};

/** Mirrors the UE TryGet*Field semantics the models rely on: a JSON null or a missing field fails. */
class FJsonObject
{
public:
	std::map<std::string, TSharedPtr<FJsonValue>> Values;

	bool TryGetStringField(const char* Name, FString& Out) const
	{
		const FJsonValue* Value = Find(Name, FJsonValue::EKind::String);
		if (!Value)
		{
			return false;
		}
		Out = Value->String;
		return true;
	}

	bool TryGetNumberField(const char* Name, double& Out) const
	{
		const FJsonValue* Value = Find(Name, FJsonValue::EKind::Number);
		if (!Value)
		{
			return false;
		}
		Out = Value->Number;
		return true;
	}

	bool TryGetBoolField(const char* Name, bool& Out) const
	{
		const FJsonValue* Value = Find(Name, FJsonValue::EKind::Bool);
		if (!Value)
		{
			return false;
		}
		Out = Value->bBool;
		return true;
	}

	bool TryGetObjectField(const char* Name, const TSharedPtr<FJsonObject>*& Out) const
	{
		const FJsonValue* Value = Find(Name, FJsonValue::EKind::Object);
		if (!Value)
		{
			return false;
		}
		Out = &Value->Object;
		return true;
	}

	bool TryGetArrayField(const char* Name, const TArray<TSharedPtr<FJsonValue>>*& Out) const
	{
		const FJsonValue* Value = Find(Name, FJsonValue::EKind::Array);
		if (!Value)
		{
			return false;
		}
		Out = &Value->Array;
		return true;
	}

private:
	const FJsonValue* Find(const char* Name, FJsonValue::EKind Kind) const
	{
		const auto Iterator = Values.find(Name);
		if (Iterator == Values.end() || !Iterator->second.IsValid() || Iterator->second->Kind != Kind)
		{
			return nullptr;
		}
		return Iterator->second.get();
	}
};

// ---- Production code ------------------------------------------------------------------------

#include "Models/HorizonLeaderboardBoard.h"
#include "../Plugins/HorizonSDK/Source/HorizonSDK/Private/Models/HorizonLeaderboardPeriod.cpp"
#include "../Plugins/HorizonSDK/Source/HorizonSDK/Private/Models/HorizonLeaderboardBoard.cpp"

// ---- Test -----------------------------------------------------------------------------------

namespace
{
	void Require(bool Condition, const char* Message)
	{
		if (!Condition)
		{
			throw std::runtime_error(Message);
		}
	}

	TSharedPtr<FJsonValue> Str(const char* Text)
	{
		auto Value = std::make_shared<FJsonValue>();
		Value->Kind = FJsonValue::EKind::String;
		Value->String = Text;
		return Value;
	}

	TSharedPtr<FJsonValue> Num(double Number)
	{
		auto Value = std::make_shared<FJsonValue>();
		Value->Kind = FJsonValue::EKind::Number;
		Value->Number = Number;
		return Value;
	}

	TSharedPtr<FJsonValue> Bool(bool bFlag)
	{
		auto Value = std::make_shared<FJsonValue>();
		Value->Kind = FJsonValue::EKind::Bool;
		Value->bBool = bFlag;
		return Value;
	}

	TSharedPtr<FJsonValue> Null()
	{
		return std::make_shared<FJsonValue>();
	}

	TSharedPtr<FJsonValue> Obj(const TSharedPtr<FJsonObject>& Object)
	{
		auto Value = std::make_shared<FJsonValue>();
		Value->Kind = FJsonValue::EKind::Object;
		Value->Object = Object;
		return Value;
	}

	TSharedPtr<FJsonValue> Arr(const std::vector<TSharedPtr<FJsonValue>>& Items)
	{
		auto Value = std::make_shared<FJsonValue>();
		Value->Kind = FJsonValue::EKind::Array;
		for (const auto& Item : Items)
		{
			Value->Array.Add(Item);
		}
		return Value;
	}

	TSharedPtr<FJsonObject> Object(std::map<std::string, TSharedPtr<FJsonValue>> Values)
	{
		auto Json = std::make_shared<FJsonObject>();
		Json->Values = std::move(Values);
		return Json;
	}

	TSharedPtr<FJsonValue> GoldValue(double Amount)
	{
		return Obj(Object({{"key", Str("gold")}, {"amount", Num(Amount)}}));
	}

	TSharedPtr<FJsonValue> Tier(double From, double To, double Amount)
	{
		return Obj(Object({{"from", Num(From)}, {"to", Num(To)}, {"values", Arr({GoldValue(Amount)})}}));
	}
}

int main()
{
	// Period window of a top/rank/around response; start null = since the schedule began.
	const auto Read = Object({{"entries", Arr({})},
		{"period", Obj(Object({{"start", Null()}, {"end", Str("2026-11-30T00:00:00Z")}}))}});
	const FHorizonLeaderboardPeriodWindow Window = FHorizonLeaderboardPeriodWindow::FromField(Read, "period");
	Require(Window.bPresent && Window.Start.IsEmpty() && Window.End == "2026-11-30T00:00:00Z", "read period window");
	Require(!FHorizonLeaderboardPeriodWindow::FromField(Object({{"entries", Arr({})}}), "period").bPresent,
		"a board without schedule has no period");

	// Board with a weekly schedule, previous period and reward tiers.
	const auto BoardJson = Object({{"key", Str("weekly")}, {"name", Str("Weekly")}, {"scoreCount", Num(12)},
		{"period", Obj(Object({
			{"type", Str("WEEKLY")}, {"weekday", Num(1)}, {"hour", Num(6)},
			{"current", Obj(Object({{"start", Str("2026-11-30T06:00:00Z")}, {"end", Str("2026-12-07T06:00:00Z")}}))},
			{"previous", Obj(Object({{"start", Str("2026-11-23T06:00:00Z")}, {"end", Str("2026-11-30T06:00:00Z")},
				{"finalAt", Str("2026-11-30T07:00:00Z")}, {"standingsFinal", Bool(true)}}))},
			{"rewards", Arr({Tier(1, 1, 1000), Tier(2, 10, 250)})},
			{"previousRewards", Arr({Tier(1, 3, 500)})},
			{"tieRule", Str("SHARED_RANK")}}))}});
	const FHorizonLeaderboardBoard Board = FHorizonLeaderboardBoard::FromJson(BoardJson);
	const FHorizonLeaderboardBoardPeriod& Period = Board.Period;
	Require(Board.ScoreMode == "BEST" && !Board.PreviousResult.bPresent, "old board defaults");
	const auto Sum = FHorizonLeaderboardBoard::FromJson(Object({{"scoreMode", Str("SUM")},
		{"previousResult", Obj(Object({{"startValue", Num(501)}, {"participants", Num(2)}, {"total", Num(501)},
			{"average", Num(250.5)}, {"highest", Num(300)}, {"durationSeconds", Num(604800)},
			{"goalAt", Str("2026-11-25T00:00:00Z")}, {"elapsedSeconds", Num(172800)}, {"nextValue", Num(0)}}))}}));
	const auto& Settled = Sum.PreviousResult;
	Require(Sum.ScoreMode == "SUM" && Settled.bPresent && Settled.Total == 501 && Settled.Participants == 2
		&& Settled.Average == 250.5 && Settled.Highest == 300 && Settled.DurationSeconds == 604800
		&& Settled.GoalAt == "2026-11-25T00:00:00Z" && Settled.ElapsedSeconds == 172800
		&& Settled.bHasNextValue && Settled.NextValue == 0 && Settled.StartValue == 501, "settled SUM");
	const auto Failed = FHorizonLeaderboardPeriodResult::FromJson(Object({{"error", Str("invalid")}}));
	Require(Failed.Error == "invalid" && Failed.GoalAt.IsEmpty() && !Failed.bHasNextValue, "no next value");
	Require(Board.Key == "weekly" && Board.ScoreCount == 12, "board fields still parse");
	Require(Period.bPresent && Period.Type == "WEEKLY" && Period.Weekday == 1 && Period.Hour == 6, "schedule");
	Require(Period.MonthDay == -1, "an absent monthDay reads -1 (0 means last day)");
	Require(Period.Current.bPresent && Period.Current.End == "2026-12-07T06:00:00Z", "current window");
	Require(Period.Previous.bStandingsFinal && Period.Previous.FinalAt == "2026-11-30T07:00:00Z", "previous window");
	Require(Period.Rewards.Num() == 2 && Period.Rewards[1].From == 2 && Period.Rewards[1].To == 10, "reward tiers");
	Require(Period.Rewards[0].Values.Num() == 1 && Period.Rewards[0].Values[0].Key == "gold"
		&& Period.Rewards[0].Values[0].Amount == 1000, "tier values");
	Require(Period.PreviousRewards.Num() == 1 && Period.NextRewards.Num() == 0, "previous and next tiers");
	Require(Period.TieRule == "SHARED_RANK", "tie rule");
	Require(!FHorizonLeaderboardBoard::FromJson(Object({{"key", Str("plain")}})).Period.bPresent,
		"a board that never had a schedule has no period");
	const auto Monthly = FHorizonLeaderboardBoardPeriod::FromJson(Object({{"type", Str("MONTHLY")}, {"monthDay", Num(0)}}));
	Require(Monthly.MonthDay == 0 && Monthly.Weekday == -1, "monthDay 0 = last day of the month");

	// Reward status: AVAILABLE, PENDING, CLAIMED, NONE and an unknown status.
	FHorizonLeaderboardRewardStatus Reward;
	Require(FHorizonLeaderboardRewardStatus::TryFromJson(Object({{"status", Str("AVAILABLE")}, {"rank", Num(2)},
		{"values", Arr({GoldValue(500)})}, {"claimableUntil", Str("2026-12-07T06:00:00Z")},
		{"period", Obj(Object({{"start", Str("2026-11-23T06:00:00Z")}, {"standingsFinal", Bool(true)}}))}}), Reward),
		"available status parses");
	Require(Reward.Status == EHorizonLeaderboardRewardState::Available && Reward.StatusName == "AVAILABLE", "available");
	FHorizonLeaderboardRewardStatus Community;
	Require(FHorizonLeaderboardRewardStatus::TryFromJson(Object({{"status", Str("AVAILABLE")}, {"values", Arr({GoldValue(25)})}}), Community)
		&& Community.Rank == 0 && Community.Values[0].Amount == 25, "contributor outside the ranked list");
	Require(Reward.Rank == 2 && Reward.Values.Num() == 1 && Reward.Values[0].Amount == 500, "rank and values");
	Require(Reward.ClaimableUntil == "2026-12-07T06:00:00Z" && Reward.Period.bStandingsFinal, "claimable until and period");
	Require(FHorizonLeaderboardRewardStatus::TryFromJson(Object({{"status", Str("PENDING")}, {"rank", Num(1)},
		{"finalAt", Str("2026-11-30T07:00:00Z")}}), Reward) && Reward.Status == EHorizonLeaderboardRewardState::Pending
		&& Reward.FinalAt == "2026-11-30T07:00:00Z", "pending with finalAt");
	Require(FHorizonLeaderboardRewardStatus::TryFromJson(Object({{"status", Str("NONE")}}), Reward)
		&& Reward.Status == EHorizonLeaderboardRewardState::None && Reward.Rank == 0 && Reward.Values.Num() == 0
		&& !Reward.Period.bPresent, "none omits every optional field");
	Require(FHorizonLeaderboardRewardStatus::TryFromJson(Object({{"status", Str("EXPIRED")}}), Reward)
		&& Reward.Status == EHorizonLeaderboardRewardState::Unknown, "an unknown status maps to Unknown");
	Require(!FHorizonLeaderboardRewardStatus::TryFromJson(Object({{"rank", Num(1)}}), Reward), "status is required");
	Require(!FHorizonLeaderboardRewardStatus::TryFromJson(nullptr, Reward), "an invalid object fails");

	// Claim answer: first claim, repeat claim (alreadyClaimed) and a broken answer.
	const auto Claimed = Obj(Object({{"status", Str("CLAIMED")}, {"rank", Num(2)}, {"values", Arr({GoldValue(500)})},
		{"claimedAt", Str("2026-12-01T10:00:00Z")}}));
	bool bAlreadyClaimed = true;
	Require(FHorizonLeaderboardRewardStatus::TryFromClaimJson(Object({{"reward", Claimed}, {"alreadyClaimed", Bool(false)}}),
		Reward, bAlreadyClaimed) && !bAlreadyClaimed, "first claim");
	Require(Reward.Status == EHorizonLeaderboardRewardState::Claimed && Reward.ClaimedAt == "2026-12-01T10:00:00Z", "claimed reward");
	Require(FHorizonLeaderboardRewardStatus::TryFromClaimJson(Object({{"reward", Claimed}, {"alreadyClaimed", Bool(true)}}),
		Reward, bAlreadyClaimed) && bAlreadyClaimed, "repeat claim reads alreadyClaimed");
	Require(!FHorizonLeaderboardRewardStatus::TryFromClaimJson(Object({{"alreadyClaimed", Bool(true)}}), Reward, bAlreadyClaimed),
		"a claim answer without reward is invalid");

	std::cout << "Unreal SDK leaderboard period model parsing passed\n";
	return 0;
}
