#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Concepts.h"

#include <coroutine>

namespace MElib::Concepts {

	template<typename T>
	concept Awaiter = requires(T t, std::coroutine_handle<> c)
	{
		{ t.await_ready() } -> same_as<bool>;
		{ t.await_suspend(c) } -> any_of<void, bool, std::coroutine_handle<>>;
		{ t.await_resume() };
	};

	template<typename T>
	concept MemberCoAwaitable = requires(T t)
	{
		{ t.operator co_await() } -> Awaiter;
	};

	template<typename T>
	concept GlobalCoAwaitable = requires(T t)
	{
		{ operator co_await(t) } -> Awaiter;
	};

	template<typename T>
	concept CoAwaitable = MemberCoAwaitable<T> || GlobalCoAwaitable<T>;

	template<typename T>
	concept Awaitable = CoAwaitable<T> || Awaiter<T>;

}

namespace MElib::Async {

	namespace Internal {

		template<Concepts::Awaitable TAwaitable>
		static auto GetAwaiter(TAwaitable&& awaitable)
		{
			if constexpr (Concepts::MemberCoAwaitable<TAwaitable>)
			{
				return std::forward<TAwaitable>(awaitable).operator co_await();
			}
			else if constexpr (Concepts::GlobalCoAwaitable<TAwaitable>)
			{
				return operator co_await(std::forward<TAwaitable>(awaitable));
			}
			else if constexpr (Concepts::Awaiter<TAwaitable>)
			{
				return std::forward<TAwaitable>(awaitable);
			}
		}

	}

	template<Concepts::Awaitable TAwaitable>
	struct AwaitableTraits
	{
		using Awaiter = decltype(Internal::GetAwaiter(std::declval<TAwaitable>()));
		using Return = decltype(std::declval<Awaiter>().await_resume());
	};

}

namespace MElib::Concepts {

	template<typename T>
	concept VoidAwaitable = Awaitable<T> && std::same_as<typename Async::AwaitableTraits<T>::Return, void>;

	template<typename T>
	concept Scheduler = requires(T scheduler, std::coroutine_handle<> handle)
	{
		{ scheduler.Schedule() } -> Awaitable;
		{ scheduler.Resume(handle) };
	};

}
