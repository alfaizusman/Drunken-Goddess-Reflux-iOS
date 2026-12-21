#pragma once
#include "CoreMinimal.h"
#include "Input/Events.h"

class UDGUI;

/**
 * Fingers instead of mouse and keys (Android).
 * On foot: the left half of the screen is a stick that starts wherever the thumb comes down, the right half turns the view, a short tap examines.
 * Everywhere else a finger works like the mouse; cards, glasses and hands are chosen with the first tap and taken with the second.
 * On the Mac, -DGTouch turns all this on with the mouse as the finger.
 */
class FDGTouch
{
public:
	static FDGTouch& Get();
	/** Touch screen, and the last thing used was not a game pad, mouse or keyboard. */
	static bool On();
	/** Returns true when the finger belongs to walking and must not reach the widgets. */
	bool Down(UDGUI* U, const FPointerEvent& E);
	bool Move(UDGUI* U, const FPointerEvent& E);
	bool Up(UDGUI* U, const FPointerEvent& E);
	void Reset(UDGUI* U);
	/** Mouse or finger on this widget: a finger arrives before the widget has noticed it. */
	static bool Over(const class UWidget* W);
	/** Where the finger last came down or moved, in points of the picture (what the mouse position is on the Mac). */
	bool Pointer(UDGUI* U, FVector2D& P) const;
	void Seen(const FPointerEvent& E) { if (E.IsTouchEvent() || E.GetEffectingButton().IsValid()) Last = FVector2D(E.GetScreenSpacePosition()); }
	/** Forward/back and sideways, -1 to 1. */
	FVector2D Stick = FVector2D::ZeroVector;
	/** Shows or hides the pictures; called while walking and when it ends. */
	void Draw(UDGUI* U);
	/** The round frame of the touch buttons (pink glow, dark middle, pink rim) around Icon; Rad in points of a 1080 line picture. */
	static TSharedRef<class SWidget> Round(TSharedRef<class SWidget> Icon, float Rad);
	/** The back button's face ("<" in that frame), for UDGUI's iOS back button. */
	static TSharedRef<class SWidget> BackIcon(float Rad);
private:
	struct FFinger { FVector2D From, At; double T = 0; int32 Job = 0; bool bMoved = false; };
	enum { Nothing, Walk, Look, Menu };
	TMap<int32, FFinger> Fingers; FVector2D Last = FVector2D(-1e6);
	TSharedPtr<class SWidget> View; FMargin Place(UDGUI* U, bool bKnob) const;
	/** From the launcher (DGLauncher.h): the stick's reach, the menu button's size, opacity, look speed, fixed or floating, places as shares of the screen. */
	float R = 130, MR = 46, Alpha = .8f, LookMul = 1; bool bFixed = false, bLoaded = false; FVector2D Home = FVector2D(.13, .72), MenuP = FVector2D(.955, .1); void Load();
	/** The window's rectangle in the same numbers as the fingers, and how many of them a 1080 line picture's point is. */
	static bool Area(UDGUI* U, FVector2D& TL, FVector2D& Size, float& Scale);
	TWeakPtr<class SWidget> Host;
};
