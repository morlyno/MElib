#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Async/Concepts.h"

#include <coroutine>
#include <atomic>

namespace MElib::Async {

	class Event
	{
	private:
		struct Awaiter
		{
			bool await_ready() const noexcept;
			bool await_suspend(std::coroutine_handle<> awaitingCoroutine) noexcept;
			void await_resume() const noexcept {}

			Awaiter(Event& event);

		private:
			Event& m_Event;
			std::coroutine_handle<> m_AwaitingCoroutine;
			Awaiter* m_Next = nullptr;

			friend class Event;
		};

	public:
		Event(bool initiallySet = false, bool autoReset = false);
		~Event();

		bool IsSet() const;
		void Reset();

		void Set();
		void Set(Concepts::Scheduler auto& scheduler);

		auto operator co_await() -> Awaiter;

	private:
		void SetAndResume(void(*resumer)(std::coroutine_handle<>, void*), void* = nullptr);

	private:
		// State encoded to:
		// not-set and no-waiter // null
		// not-set and    waiter // waiter
		//     set and no-waiter // this
		//     set and    waiter // this
		std::atomic<void*> m_State;
		const bool m_AutoReset;
	};

}

namespace MElib::Async {

	void Event::Set(Concepts::Scheduler auto& scheduler)
	{
		using SchedulerType = std::remove_cvref_t<decltype(scheduler)>;
		SetAndResume([](std::coroutine_handle<> handle, void* scheduler)
		{
			static_cast<SchedulerType*>(scheduler)->Resume(handle);
		}, &scheduler);
	}

}
