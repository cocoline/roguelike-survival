#include "Game/SurvivalHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Game/SurvivalPlayerController.h"

void ASurvivalHUD::DrawHUD()
{
	Super::DrawHUD();

	const ASurvivalPlayerController* Controller = Cast<ASurvivalPlayerController>(PlayerOwner);
	const rs::Battle* Battle = Controller ? Controller->GetBattle() : nullptr;
	if (!Battle || !Canvas)
	{
		return;
	}
	const float Unit = Canvas->ClipY / 1080.f;
	for (const rs::Enemy& Enemy : Battle->enemies)
	{
		if (Enemy.hp >= Enemy.maxHp || Enemy.def->IsBoss())
		{
			continue;
		}
		const FVector Screen = Project(FVector(Enemy.pos.x, Enemy.pos.y, 150.f * Enemy.def->size));
		if (Screen.Z <= 0.f)
		{
			continue;
		}
		const float Width = 54.f * Unit, Height = 6.f * Unit;
		const float X = static_cast<float>(Screen.X) - Width / 2, Y = static_cast<float>(Screen.Y);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 1, Y - 1, Width + 2, Height + 2);
		DrawRect(FLinearColor(0.85f, 0.12f, 0.12f), X, Y, Width * FMath::Clamp(Enemy.hp / Enemy.maxHp, 0.f, 1.f), Height);
	}
	for (const rs::DamageText& Text : Battle->texts)
	{
		const FVector Screen = Project(FVector(Text.pos.x, Text.pos.y, 150.f + 130.f * Text.age));
		if (Screen.Z <= 0.f)
		{
			continue;
		}
		FLinearColor Color = Text.onHero ? FLinearColor(1.f, 0.15f, 0.15f) : (Text.crit ? FLinearColor(1.f, 0.75f, 0.1f) : FLinearColor::White);
		Color.A = FMath::Clamp(2.f - Text.age * 2.8f, 0.f, 1.f);
		DrawText(FString::FromInt(Text.amount), Color, static_cast<float>(Screen.X), static_cast<float>(Screen.Y), GEngine->GetMediumFont(), (Text.crit || Text.onHero ? 1.8f : 1.2f) * Unit);
	}
}
