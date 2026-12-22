#pragma once

#include "CoreMinimal.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Rules/RsUi.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SLeafWidget.h"

class ASurvivalPlayerController;

/** Dessine la liste de commandes produite par rs::ui et reçoit le texte tapé pendant la saisie d'un nom. */
class SSurvivalUI : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSurvivalUI) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, ASurvivalPlayerController* InOwner);

	/** Pendant la saisie, l'élément prend le clavier ; sinon il laisse tout passer au jeu. */
	void SetTyping(bool bInTyping);
	/** Texte tapé depuis le dernier appel, et nombre d'effacements. */
	std::string TakeTyped(bool& bOutErase);

	/** Largeur d'un texte, dans l'unité de rs::ui. */
	static float Measure(const std::string& Text, float Size, bool bBold);
	/** Unités de rs::ui -> pixels, pour un écran donné. */
	static float ScaleFor(float Width, float Height) { return FMath::Max(0.1f, FMath::Min(Height / 1080.f, Width / 1760.f)); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual bool SupportsKeyboardFocus() const override { return bTyping; }
	// Par défaut un élément actif garde les flèches et la manette pour lui : ici, tout doit revenir au jeu.
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override { return FReply::Unhandled(); }
	virtual FReply OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent) override { return FReply::Unhandled(); }
	virtual FReply OnKeyChar(const FGeometry& MyGeometry, const FCharacterEvent& InCharacterEvent) override;

private:
	TWeakObjectPtr<ASurvivalPlayerController> Owner;
	mutable FSlateBrush BoxBrush;
	mutable std::vector<int> Layers;
	std::string Typed;
	bool bTyping = false;
	bool bErase = false;
};
