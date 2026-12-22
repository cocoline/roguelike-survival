#include "UI/SurvivalUI.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/SurvivalGameInstance.h"
#include "Game/SurvivalPlayerController.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include <unordered_map>

namespace SurvivalUI
{
	FLinearColor Color(uint32 Argb)
	{
		return FLinearColor(FColor(static_cast<uint8>(Argb >> 16), static_cast<uint8>(Argb >> 8), static_cast<uint8>(Argb), static_cast<uint8>(Argb >> 24)));
	}
	/** rs::ui compte en pixels, Slate en points (96 ppp). */
	FSlateFontInfo Font(float Size, bool bBold)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size * 0.75f);
	}
}

void SSurvivalUI::Construct(const FArguments& InArgs, ASurvivalPlayerController* InOwner)
{
	Owner = InOwner;
	BoxBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
	BoxBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	SetVisibility(EVisibility::HitTestInvisible);
	ForceVolatile(true); // redessiné à chaque image
}

FVector2D SSurvivalUI::ComputeDesiredSize(float LayoutScaleMultiplier) const { return FVector2D(1920.0, 1080.0); }

float SSurvivalUI::Measure(const std::string& Text, float Size, bool bBold)
{
	// Les mêmes textes reviennent à chaque image : une seule mesure suffit.
	static std::unordered_map<std::string, float> Known;
	std::string Key = Text;
	Key += bBold ? '\x01' : '\x02';
	Key += std::to_string(FMath::RoundToInt(Size * 100.f));
	const auto Found = Known.find(Key);
	if (Found != Known.end())
	{
		return Found->second;
	}
	if (Known.size() > 4000)
	{
		Known.clear();
	}
	const float Width = static_cast<float>(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(ToFString(Text), SurvivalUI::Font(Size, bBold)).X);
	Known.emplace(std::move(Key), Width);
	return Width;
}

void SSurvivalUI::SetTyping(bool bInTyping)
{
	if (bTyping != bInTyping)
	{
		bTyping = bInTyping;
		Typed.clear();
		bErase = false;
		SetVisibility(bTyping ? EVisibility::Visible : EVisibility::HitTestInvisible);
		if (!bTyping)
		{
			FSlateApplication::Get().SetAllUserFocusToGameViewport();
		}
	}
	if (bTyping && !HasKeyboardFocus())
	{
		FSlateApplication::Get().SetKeyboardFocus(SharedThis(this), EFocusCause::SetDirectly);
	}
}

std::string SSurvivalUI::TakeTyped(bool& bOutErase)
{
	bOutErase = bErase;
	bErase = false;
	std::string Result;
	Result.swap(Typed);
	return Result;
}

FReply SSurvivalUI::OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent)
{
	if (!bTyping)
	{
		return FReply::Unhandled();
	}
	const TCHAR Letter = InCharacterEvent.GetCharacter();
	if (Letter == TEXT('\b'))
	{
		bErase = true;
	}
	else if (Letter >= 32 && Letter != 127 && !(Letter >= 0xD800 && Letter <= 0xDFFF))
	{
		FString One;
		One.AppendChar(Letter);
		Typed += ToStd(One);
	}
	return FReply::Handled();
}

int32 SSurvivalUI::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const ASurvivalPlayerController* Controller = Owner.Get();
	const rs::Game* Core = Controller ? Controller->GetCore() : nullptr;
	if (!Core)
	{
		return LayerId;
	}
	const auto Local = AllottedGeometry.GetLocalSize();
	const float Scale = ScaleFor(static_cast<float>(Local.X), static_cast<float>(Local.Y));
	const auto Place = [&AllottedGeometry, Scale](const rs::ui::Rect& R)
	{
		return AllottedGeometry.ToPaintGeometry(FVector2f(R.w, R.h), FSlateLayoutTransform(Scale, FVector2f(R.x * Scale, R.y * Scale)));
	};
	// Les éléments qui ne se touchent pas partagent une couche : Slate les dessine alors ensemble.
	rs::ui::Layers(Core->ui.cmds, Core->ui.W, Core->ui.H, Layers);
	int32 Clips = 0;
	int32 Highest = LayerId;
	for (size_t Index = 0; Index < Core->ui.cmds.size(); ++Index)
	{
		const rs::ui::Cmd& Cmd = Core->ui.cmds[Index];
		const int32 Layer = LayerId + Layers[Index];
		Highest = FMath::Max(Highest, Layer);
		const bool bVisible = Cmd.r.w > 0.f && Cmd.r.h > 0.f;
		switch (Cmd.kind)
		{
		case rs::ui::CmdKind::Box:
			if (bVisible)
			{
				const bool bOutline = Cmd.stroke > 0.f && (Cmd.border >> 24) != 0;
				BoxBrush.OutlineSettings.CornerRadii = FVector4(Cmd.radius, Cmd.radius, Cmd.radius, Cmd.radius);
				BoxBrush.OutlineSettings.Color = FSlateColor(bOutline ? SurvivalUI::Color(Cmd.border) : FLinearColor::Transparent);
				BoxBrush.OutlineSettings.Width = bOutline ? Cmd.stroke : 0.f;
				FSlateDrawElement::MakeBox(OutDrawElements, Layer, Place(Cmd.r), &BoxBrush, ESlateDrawEffect::None, SurvivalUI::Color(Cmd.color));
			}
			break;
		case rs::ui::CmdKind::Image:
			if (const FSlateBrush* Icon = bVisible ? Controller->FindIcon(Cmd.text) : nullptr)
			{
				FSlateDrawElement::MakeBox(OutDrawElements, Layer, Place(Cmd.r), Icon, ESlateDrawEffect::None, SurvivalUI::Color(Cmd.color));
			}
			break;
		case rs::ui::CmdKind::Text:
			FSlateDrawElement::MakeText(OutDrawElements, Layer, Place(Cmd.r), ToFString(Cmd.text), SurvivalUI::Font(Cmd.size, Cmd.bold), ESlateDrawEffect::None, SurvivalUI::Color(Cmd.color));
			break;
		case rs::ui::CmdKind::Clip:
			OutDrawElements.PushClip(FSlateClippingZone(Place(Cmd.r)));
			++Clips;
			break;
		case rs::ui::CmdKind::Unclip:
			if (Clips > 0)
			{
				OutDrawElements.PopClip();
				--Clips;
			}
			break;
		}
	}
	for (; Clips > 0; --Clips)
	{
		OutDrawElements.PopClip();
	}
	return Highest;
}
