# Steam Integration with the horizOn Unreal SDK

Steam Integration connects a game sold on Steam to horizOn. A player who starts the game through Steam
gets a horizOn account without a password. Steam friends who play the game become horizOn friends,
and horizOn achievements carry the API name of the matching Steam achievement.

The horizOn plugin takes no Steamworks dependency. Your game keeps its own Steam integration and
passes values in: a Web API ticket as hex string, a list of Steam IDs, and the Steam API names it
gets back. The example below uses the Steamworks SDK through the engine's Steam plugin
(`OnlineSubsystemSteam`). It lives in this document only and is not compiled into the plugin.

Studio setup (App ID, publisher Web API key, Steam API names on achievements) happens in the
horizOn Dashboard. See the Steam guide of the [Quickstart](https://horizon.pm/quickstart).

## SDK surface

| Purpose | C++ | Blueprint |
|---|---|---|
| Sign in, create on first start | `Horizon->Auth->SignInSteam(TicketHex, DisplayName, bCreateIfMissing, Complete)` | async node **Sign In Steam** |
| Link Steam to the signed-in user | `Horizon->Auth->LinkSteam(TicketHex, Complete)` | async node **Link Steam** |
| Add email, Google or Apple to any signed-in user | `LinkEmail`, `LinkGoogle`, `LinkApple` (guest or not) | |
| Steam friends who play | `Horizon->Friends->MatchSteamFriends(SteamIds, Complete)` | `RequestSteamFriendsMatch` and event `OnSteamFriendsMatchResult` |
| Steam names of unlocked achievements | `Horizon->Achievements->GetUnlockedSteamApiNames()` | same, pure node |
| Ticket identity | `HORIZON_STEAM_TICKET_IDENTITY` (`"horizon"`) | `GetSteamTicketIdentity` |

Request every ticket with the identity `horizon` and a fresh ticket for every `SignInSteam` and
`LinkSteam` call. The SDK sends Steam calls exactly once and never retries them with the same
ticket.

`SignInSteam` and `LinkSteam` complete with `(bool bSuccess, const FHorizonSteamAuthResult& Result,
const FString& Code, const FString& Message)`. `Result.bCreated` tells whether sign in created the
user, `Result.SteamId` holds the verified Steam ID. Failure codes:

| Code | Meaning |
|---|---|
| `INVALID_STEAM_TICKET` | Valve rejected the ticket, or identity or App ID do not match |
| `STEAM_NOT_CONFIGURED` | Steam is not enabled for this API key in the Dashboard |
| `STEAM_NOT_OWNED` | "Require ownership" is on and this Steam account does not own the app |
| `STEAM_UNAVAILABLE` | Valve did not answer. Nothing was created. Try again later with a new ticket |
| `USER_NOT_FOUND` | Sign in with `bCreateIfMissing` false and no user for this Steam ID |
| `PROVIDER_ALREADY_SET` | Link: the user already has this provider |
| `PROVIDER_ALREADY_LINKED` | Link: the provider belongs to another user of this API key |
| `NOT_SUPPORTED` | The backend has no Steam Integration, for example a simpleServer |
| `INVALID_REQUEST` | The ticket is not 1 to 4096 hex characters, nothing was sent |
| `SESSION_REQUIRED` | Link without a signed-in user |
| `SESSION_CHANGED` | Link: the player signed out or switched while the request ran. Nothing was changed locally |

`MatchSteamFriends` sends 1 to 2000 Steam IDs (17 digits each, duplicates are dropped). The result
`FHorizonSteamFriendsMatch` lists the players of this game among them with `UserId`, public
`Display` and `State` (`FRIEND`, `REQUEST_SENT`, `INCOMING`, `LIMIT_REACHED`,
`BLOCKED_OR_UNAVAILABLE`, `NONE`), plus `bAutoFriends` and `FriendsRevision`. With auto friends on,
two players who have each other in their Steam friend lists become horizOn friends once both
matched. A cached friends snapshot is reloaded before the callback when `FriendsRevision` is newer,
so `GetCurrentFriends()` is current. One match is allowed per player every 10 minutes:
`RATE_LIMITED` carries `Result.RetryAfterSeconds`. Other codes are `STEAM_NOT_LINKED` (the player
has no Steam ID), `INVALID_REQUEST`, `SESSION_REQUIRED`, `REQUEST_IN_PROGRESS` and `NOT_SUPPORTED`.

Achievement definitions carry `SteamApiName` (empty when none is set). Unlock and statistic results
keep `NewlyUnlocked` as keys and add `NewlyUnlockedSteamApiNames`, the Steam API names of the new
unlocks that have one.

## Example: the four steps with Steamworks

### Project setup

1. Enable the **Online Subsystem Steam** plugin and set Steam as platform service in
   `Config/DefaultEngine.ini` as described in Epic's Online Subsystem Steam documentation, with
   your own App ID.
2. In your game module's `Build.cs`:

```csharp
PrivateDependencyModuleNames.AddRange(new string[] { "HorizonSDK", "OnlineSubsystemSteam" });
AddEngineThirdPartyPrivateStaticDependencies(Target, "Steamworks");
```

`GetAuthTicketForWebApi` needs Steamworks SDK 1.57 or newer. Check the Steamworks version the
engine ships under `Engine/Source/ThirdParty/Steamworks`. The Steam client pumps callbacks through
the Online Subsystem, so the ticket callback below arrives without extra code.

### HorizonSteamExample.h

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HorizonSteamExample.generated.h"

class FHorizonSteamWebApiTicket;

/** Steam Integration in four steps: sign in, friends, achievements, backfill after linking. */
UCLASS()
class AHorizonSteamExample : public AActor
{
	GENERATED_BODY()

public:
	/** 1. Sign in with Steam, creating the horizOn user on the first start. */
	UFUNCTION(BlueprintCallable, Category = "horizOn Steam Example")
	void SignIn();

	/** 2. Match the Steam friends once per session. */
	UFUNCTION(BlueprintCallable, Category = "horizOn Steam Example")
	void MatchFriends();

	/** 3. Unlock a horizOn achievement and set the Steam achievement. */
	UFUNCTION(BlueprintCallable, Category = "horizOn Steam Example")
	void UnlockAchievement(const FString& Key);

	/** 4. Link Steam to an existing user, then set all achievements it already unlocked. */
	UFUNCTION(BlueprintCallable, Category = "horizOn Steam Example")
	void LinkAndBackfill();

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	TSharedPtr<FHorizonSteamWebApiTicket> Ticket;

	void RequestTicket(TFunction<void(const FString& TicketHex)> Done);
	void Backfill();
	static void SetSteamAchievements(const TArray<FString>& SteamApiNames);
};
```

### HorizonSteamExample.cpp

```cpp
#include "HorizonSteamExample.h"
#include "HorizonSubsystem.h"
#include "HorizonTypes.h"
#include "Managers/HorizonAchievementsManager.h"
#include "Managers/HorizonAuthManager.h"
#include "Managers/HorizonFriendsManager.h"
#include "Engine/GameInstance.h"

THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
THIRD_PARTY_INCLUDES_END

/** Requests one Web API ticket for horizOn and cancels it after use. Small helper, not part of the SDK. */
class FHorizonSteamWebApiTicket
{
public:
	explicit FHorizonSteamWebApiTicket(TFunction<void(const FString&)> InDone) : Done(MoveTemp(InDone))
	{
		Handle = SteamUser() ? SteamUser()->GetAuthTicketForWebApi(HORIZON_STEAM_TICKET_IDENTITY) : k_HAuthTicketInvalid;
		if (Handle == k_HAuthTicketInvalid)
		{
			Finish(FString());
		}
	}
	~FHorizonSteamWebApiTicket()
	{
		if (Handle != k_HAuthTicketInvalid && SteamUser())
		{
			SteamUser()->CancelAuthTicket(Handle);
		}
	}

private:
	STEAM_CALLBACK(FHorizonSteamWebApiTicket, OnTicket, GetTicketForWebApiResponse_t);

	void Finish(const FString& Hex)
	{
		if (Done)
		{
			TFunction<void(const FString&)> Callback = MoveTemp(Done);
			Done = nullptr;
			Callback(Hex);
		}
	}

	HAuthTicket Handle = k_HAuthTicketInvalid;
	TFunction<void(const FString&)> Done;
};

void FHorizonSteamWebApiTicket::OnTicket(GetTicketForWebApiResponse_t* Response)
{
	if (Response->m_hAuthTicket != Handle)
	{
		return;
	}
	Finish(Response->m_eResult == k_EResultOK ? BytesToHex(Response->m_rgubTicket, Response->m_cubTicket) : FString());
}

static UHorizonSubsystem* Horizon(const AActor* Actor)
{
	UGameInstance* Instance = Actor->GetGameInstance();
	return Instance ? Instance->GetSubsystem<UHorizonSubsystem>() : nullptr;
}

void AHorizonSteamExample::RequestTicket(TFunction<void(const FString&)> Done)
{
	// A fresh ticket for every horizOn call. The previous one is cancelled here.
	Ticket = MakeShared<FHorizonSteamWebApiTicket>(MoveTemp(Done));
}

void AHorizonSteamExample::SignIn()
{
	TWeakObjectPtr<AHorizonSteamExample> Weak(this);
	RequestTicket([Weak](const FString& TicketHex)
	{
		UHorizonSubsystem* SDK = Weak.IsValid() ? Horizon(Weak.Get()) : nullptr;
		if (!SDK || TicketHex.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[SteamExample] No Steam ticket. Is Steam running?"));
			return;
		}
		const FString Persona = UTF8_TO_TCHAR(SteamFriends()->GetPersonaName());
		SDK->Auth->SignInSteam(TicketHex, Persona, true, FOnSteamAuthComplete::CreateLambda(
			[](bool bOk, const FHorizonSteamAuthResult& Result, const FString& Code, const FString& Message)
			{
				UE_LOG(LogTemp, Log, TEXT("[SteamExample] Sign in %s, created=%d, steamId=%s %s %s"),
					bOk ? TEXT("ok") : TEXT("failed"), Result.bCreated, *Result.SteamId, *Code, *Message);
			}));
	});
}

void AHorizonSteamExample::MatchFriends()
{
	UHorizonSubsystem* SDK = Horizon(this);
	if (!SDK || !SteamFriends())
	{
		return;
	}
	TArray<FString> SteamIds;
	const int32 Count = SteamFriends()->GetFriendCount(k_EFriendFlagImmediate);
	for (int32 Index = 0; Index < Count && SteamIds.Num() < 2000; ++Index)
	{
		const CSteamID Friend = SteamFriends()->GetFriendByIndex(Index, k_EFriendFlagImmediate);
		SteamIds.Add(FString::Printf(TEXT("%llu"), Friend.ConvertToUint64()));
	}
	if (SteamIds.IsEmpty())
	{
		return;
	}
	SDK->Friends->MatchSteamFriends(SteamIds, FOnSteamFriendsMatchComplete::CreateLambda(
		[](bool bOk, const FHorizonSteamFriendsMatch& Result, const FString& Code, const FString& Message)
		{
			if (!bOk)
			{
				// RATE_LIMITED: one match per 10 minutes, Result.RetryAfterSeconds says when.
				UE_LOG(LogTemp, Warning, TEXT("[SteamExample] Match failed: %s %s (retry in %d s)"), *Code, *Message, Result.RetryAfterSeconds);
				return;
			}
			for (const FHorizonSteamFriendMatch& Match : Result.Matches)
			{
				UE_LOG(LogTemp, Log, TEXT("[SteamExample] %s plays as %s: %s"), *Match.SteamId, *Match.Display.Name, *Match.State);
			}
		}));
}

void AHorizonSteamExample::UnlockAchievement(const FString& Key)
{
	UHorizonSubsystem* SDK = Horizon(this);
	if (!SDK || !SDK->Auth->IsSignedIn())
	{
		return;
	}
	SDK->Achievements->Unlock(SDK->Auth->GetCurrentUser().UserId, Key, FOnAchievementUnlockComplete::CreateLambda(
		[](bool bOk, const FHorizonAchievementUnlockResponse& Result, const FString& Code, const FString& Message)
		{
			if (bOk)
			{
				// The game sets the Steam achievement. horizOn makes no Steam call.
				SetSteamAchievements(Result.NewlyUnlockedSteamApiNames);
			}
		}));
}

void AHorizonSteamExample::LinkAndBackfill()
{
	TWeakObjectPtr<AHorizonSteamExample> Weak(this);
	RequestTicket([Weak](const FString& TicketHex)
	{
		UHorizonSubsystem* SDK = Weak.IsValid() ? Horizon(Weak.Get()) : nullptr;
		if (!SDK || TicketHex.IsEmpty())
		{
			return;
		}
		SDK->Auth->LinkSteam(TicketHex, FOnSteamAuthComplete::CreateLambda(
			[Weak](bool bOk, const FHorizonSteamAuthResult& Result, const FString& Code, const FString& Message)
			{
				// PROVIDER_ALREADY_SET means Steam is linked already, the backfill is still useful.
				if ((bOk || Code == TEXT("PROVIDER_ALREADY_SET")) && Weak.IsValid())
				{
					Weak->Backfill();
				}
			}));
	});
}

void AHorizonSteamExample::Backfill()
{
	UHorizonSubsystem* SDK = Horizon(this);
	if (!SDK || !SDK->Auth->IsSignedIn())
	{
		return;
	}
	UHorizonAchievementsManager* Achievements = SDK->Achievements;
	Achievements->GetAchievements(SDK->Auth->GetCurrentUser().UserId, FOnAchievementsComplete::CreateWeakLambda(Achievements,
		[Achievements](bool bOk, const FHorizonAchievementsSnapshot&, const FString&, const FString&)
		{
			if (bOk)
			{
				SetSteamAchievements(Achievements->GetUnlockedSteamApiNames());
			}
		}));
}

void AHorizonSteamExample::SetSteamAchievements(const TArray<FString>& SteamApiNames)
{
	if (SteamApiNames.IsEmpty() || !SteamUserStats())
	{
		return;
	}
	for (const FString& Name : SteamApiNames)
	{
		SteamUserStats()->SetAchievement(TCHAR_TO_UTF8(*Name));
	}
	SteamUserStats()->StoreStats();
}

void AHorizonSteamExample::EndPlay(const EEndPlayReason::Type Reason)
{
	Ticket.Reset();
	Super::EndPlay(Reason);
}
```

`BytesToHex` returns upper case hex, which the server accepts. Statistics work the same way:
`FHorizonStatisticsSnapshot::NewlyUnlockedSteamApiNames` lists the Steam names of achievements a
statistic update unlocked.

## simpleServer

The simpleServer has no Steam Integration in this version. All Steam calls complete with `NOT_SUPPORTED`.
