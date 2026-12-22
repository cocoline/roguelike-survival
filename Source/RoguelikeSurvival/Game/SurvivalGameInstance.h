#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Rules/RsProfile.h"
#include "SurvivalGameInstance.generated.h"

inline FString ToFString(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
inline std::string ToStd(const FString& Text) { return std::string(TCHAR_TO_UTF8(*Text)); }

/** Possède le contenu du jeu (JSON) et le profil du joueur, et s'occupe de la sauvegarde. */
UCLASS()
class ROGUELIKESURVIVAL_API USurvivalGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	void SaveProfile();

	rs::Content GameContent;
	rs::Profile PlayerProfile;
};
