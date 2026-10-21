#pragma once

#include "MElib/Core/Core.h"

#include "MElib/Async/Concepts.h"
#include "MElib/Threading/Future.h"

namespace MElib::Async {

	namespace Pipe {

		struct AsFutureFn
		{
			template<typename Awaitable>
			static auto operator()(Awaitable awaitable) -> Future<typename AwaitableTraits<Awaitable>::Return>
			{
				co_return co_await awaitable;
			}
		};

		static constexpr AsFutureFn AsFuture;

		struct FutureGetFn
		{
			template<typename T>
			static auto operator()(MElib::Future<T>& future) -> T
			{
				return future.Get();
			}

			template<typename T>
			static auto operator()(MElib::Future<T>&& future) -> T
			{
				return std::move(future).Get();
			}

			template<Concepts::CoAwaitable Awaitable>
			static auto operator()(Awaitable&& awaitable) -> TypeTraits::template_parameter_at<std::invoke_result_t<AsFutureFn, Awaitable>, 0>
			{
				return AsFuture(std::forward<Awaitable>(awaitable)).Get();
			}
		};

		static constexpr FutureGetFn Get;


		template<typename Lhs>
		decltype(auto) operator|(Lhs&& lhs, AsFutureFn)
		{
			return AsFuture(std::forward<Lhs>(lhs));
		}

		template<typename Lhs>
		decltype(auto) operator|(Lhs&& lhs, FutureGetFn)
		{
			return Get(std::forward<Lhs>(lhs));
		}

	}

	using Pipe::AsFuture;
	using Pipe::Get;

}
