// Small coroutines for scenes: code that reads top to bottom and waits along the way. Pass arguments by value.
#pragma once
#include "CoreMinimal.h"
#include <coroutine>

struct FDGTask;
struct FDGCo
{
	struct promise_type; typedef std::coroutine_handle<promise_type> FHandle;
	struct promise_type
	{
		FHandle Parent; FDGTask* Task = nullptr;
		FDGCo get_return_object() { return FDGCo(FHandle::from_promise(*this)); }
		std::suspend_always initial_suspend() noexcept { return {}; }
		struct FFinal { bool await_ready() noexcept { return false; } std::coroutine_handle<> await_suspend(FHandle Me) noexcept; void await_resume() noexcept {} };
		FFinal final_suspend() noexcept { return {}; }
		void return_void() {}
		void unhandled_exception() {}
	};
	FHandle H;
	FDGCo() {}
	explicit FDGCo(FHandle X) : H(X) {}
	FDGCo(FDGCo&& O) : H(O.H) { O.H = nullptr; }
	FDGCo& operator=(FDGCo&& O) { if (this != &O) { if (H) H.destroy(); H = O.H; O.H = nullptr; } return *this; }
	FDGCo(const FDGCo&) = delete;
	~FDGCo() { if (H) H.destroy(); }
	// waiting for another scene to finish
	bool await_ready() const { return !H || H.done(); }
	std::coroutine_handle<> await_suspend(FHandle P);
	void await_resume() {}
};
/** One running scene. */
struct FDGTask
{
	FDGCo Root; FDGCo::FHandle Leaf; TFunction<bool()> Wait; int32 Id = 0; bool bDone = false, bKill = false, bRunning = false; FString Name;
	void Start(FDGCo&& C) { Root = MoveTemp(C); Leaf = Root.H; if (Leaf) Leaf.promise().Task = this; else bDone = true; }
	void Tick()
	{
		if (bDone || bKill || bRunning) return;
		if (Wait) { if (!Wait()) return; Wait = nullptr; }
		bRunning = true; Leaf.resume(); bRunning = false;
	}
};
inline std::coroutine_handle<> FDGCo::promise_type::FFinal::await_suspend(FHandle Me) noexcept
{
	promise_type& P = Me.promise();
	if (P.Parent) { P.Task->Leaf = P.Parent; return P.Parent; }
	P.Task->bDone = true; return std::noop_coroutine();
}
inline std::coroutine_handle<> FDGCo::await_suspend(FHandle P) { H.promise().Parent = P; H.promise().Task = P.promise().Task; P.promise().Task->Leaf = H; return H; }
/** co_await Until([...]{ return done; }) */
struct Until
{
	TFunction<bool()> P; explicit Until(TFunction<bool()> F) : P(MoveTemp(F)) {}
	bool await_ready() const { return P(); }
	void await_suspend(FDGCo::FHandle H) { H.promise().Task->Wait = MoveTemp(P); }
	void await_resume() {}
};
