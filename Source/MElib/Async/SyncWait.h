#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Utilities.h"

#include "MElib/Async/Concepts.h"
#include "MElib/Async/Internal/PromiseResult.h"

#include <atomic>
#include <coroutine>

namespace MElib::Async {

	namespace Internal {

		template<typename Return>
		class SyncWaitPromise : public PromiseResult<Return>
		{
		public:
			using coroutine_handle = std::coroutine_handle<SyncWaitPromise<Return>>;

		private:
			struct FinalSuspend
			{
				bool await_ready() const noexcept { return false; }
				void await_suspend(coroutine_handle coroutine) const noexcept { coroutine.promise().OnFinalSuspend(); }
				void await_resume() const noexcept {}
			};

		public:
			auto get_return_object() noexcept { return coroutine_handle::from_promise(*this); }
			auto initial_suspend() noexcept -> std::suspend_always { return {}; }
			auto final_suspend() noexcept -> FinalSuspend { return {}; }

			void Start(std::atomic<bool>& finished)
			{
				m_Finished = &finished;
				coroutine_handle::from_promise(*this).resume();
			}

			void OnFinalSuspend()
			{
				m_Finished->store(true);
				m_Finished->notify_all();
			}

		private:
			std::atomic<bool>* m_Finished = nullptr;
		};

		template<typename Return>
		struct SyncWaitTag {};

		template<typename Awaitable, typename Return>
		auto MakeSyncWaitTask(SyncWaitTag<Return>, Awaitable&& awaitable) -> SyncWaitPromise<Return>::coroutine_handle
		{
			co_return co_await std::forward<Awaitable>(awaitable);
		}

		struct CoroutineGuard
		{
			std::coroutine_handle<> Coroutine;

			CoroutineGuard() = default;
			CoroutineGuard(std::coroutine_handle<> coroutine)
				: Coroutine(coroutine)
			{}

			~CoroutineGuard()
			{
				if (Coroutine)
					Coroutine.destroy();
			}
		};

	}

	namespace Pipe {

		struct SyncWaitFn
		{
			template<typename Awaitable, typename Return = AwaitableTraits<Awaitable>::Return>
			static auto operator()(Awaitable&& awaitable) -> Return
			{
				Internal::CoroutineGuard guard;

				auto coroutine = Internal::MakeSyncWaitTask(Internal::SyncWaitTag<Return>{}, std::forward<Awaitable>(awaitable));
				guard.Coroutine = coroutine;

				std::atomic<bool> finished;
				coroutine.promise().Start(finished);
				finished.wait(false);

				return coroutine.promise().Result();
			}
		};

		static constexpr SyncWaitFn SyncWait;

		template<typename Lhs>
		decltype(auto) operator|(Lhs&& lhs, SyncWaitFn)
		{
			return SyncWait(std::forward<Lhs>(lhs));
		}

	}

	using Pipe::SyncWait;

}

template<typename Return, typename... Args>
struct std::coroutine_traits<std::coroutine_handle<MElib::Async::Internal::SyncWaitPromise<Return>>, MElib::Async::Internal::SyncWaitTag<Return>, Args...>
{
	using promise_type = MElib::Async::Internal::SyncWaitPromise<Return>;
};
