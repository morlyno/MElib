#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Async/Concepts.h"

#include <coroutine>
#include <utility>

namespace MElib::Async {

	namespace Internal {

		class SimpleSuspendedPromise
		{
		public:
			using coroutine_handle = std::coroutine_handle<SimpleSuspendedPromise>;

		public:
			auto get_return_object() noexcept { return coroutine_handle::from_promise(*this); }
			auto initial_suspend() noexcept -> std::suspend_always { return {}; }
			auto final_suspend() noexcept -> std::suspend_never { return {}; }

			void return_void() noexcept {}
			void unhandled_exception() {}

		};

		auto MakeSuspendedCoroutine(Concepts::VoidAwaitable auto awaitable) -> std::coroutine_handle<SimpleSuspendedPromise>
		{
			co_await awaitable;
			co_return;
		}

		template<typename Function, typename... Args>
		auto _MakeSuspendedCoroutine(Function&& function, Args... args) -> std::coroutine_handle<SimpleSuspendedPromise>
		{
			if constexpr (Concepts::VoidAwaitable<std::invoke_result_t<Function, Args...>>)
				co_await function(std::forward<Args>(args)...);
			else
				function(std::forward<Args>(args)...);
			co_return;
		}

		template<typename Function>
			requires (Concepts::invocable_r<Function, void> || Concepts::VoidAwaitable<std::invoke_result_t<Function>>)
		auto MakeSuspendedCoroutine(TypeTraits::pack<>, Function&& function) -> std::coroutine_handle<SimpleSuspendedPromise>
		{
			if constexpr (Concepts::Awaitable<Function>)
				co_await function();
			else
				function();
			co_return;
		}

		template<typename Function, typename... FunctionArgs, typename... Args>
			requires (Concepts::invocable_r<Function, void, Args...> || Concepts::VoidAwaitable<std::invoke_result_t<Function, Args...>>)
		auto MakeSuspendedCoroutine(TypeTraits::pack<FunctionArgs...>, Function&& function, Args&&... args) -> std::coroutine_handle<SimpleSuspendedPromise>
		{
			return _MakeSuspendedCoroutine<Function, FunctionArgs...>(std::forward<Function>(function), std::forward<Args>(args)...);
		}

	}

}

template<typename... Args>
struct std::coroutine_traits<std::coroutine_handle<MElib::Async::Internal::SimpleSuspendedPromise>, Args...>
{
	using promise_type = MElib::Async::Internal::SimpleSuspendedPromise;
};
