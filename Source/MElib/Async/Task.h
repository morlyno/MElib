#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Concepts.h"

#include "MElib/Async/Internal/PromiseResult.h"

#include <coroutine>
#include <variant>
#include <stdexcept>

namespace MElib::Async {

	namespace Internal {

		template<typename T, typename TPromise>
		class Task;

		template<typename T, typename TInitalSuspend>
		class TaskPromise : public PromiseResult<T>
		{
		public:
			using value_type = T;
			using Task = Task<T, TaskPromise>;

			struct FinalSuspend
			{
				bool await_ready() const noexcept { return false; }

				template<typename TPromise>
				auto await_suspend(std::coroutine_handle<TPromise> handle) noexcept -> std::coroutine_handle<>
				{
					auto& promise = handle.promise();
					if (!promise.m_Continuation)
						return std::noop_coroutine();

					return promise.m_Continuation;
				}

				void await_resume() noexcept {}
			};

		public:
			auto get_return_object() noexcept -> Task;
			auto initial_suspend() const noexcept -> TInitalSuspend { return {}; }
			auto final_suspend() const noexcept -> FinalSuspend { return {}; }

			void SetContinuation(std::coroutine_handle<> coroutine)
			{
				m_Continuation = coroutine;
			}

		protected:
			std::coroutine_handle<> m_Continuation;

		};

		template<typename T, typename TPromise>
		class [[nodiscard]] Task
		{
		public:
			using value_type = T;
			using promise_type = TPromise;
			using coroutine_handle = std::coroutine_handle<promise_type>;

			struct AwaitableBase;

		public:
			Task() noexcept = default;
			explicit Task(coroutine_handle coroutine) noexcept;
			Task(Task&& other) noexcept;
			~Task();

			Task(const Task&) = delete;
			Task& operator=(const Task&) = delete;

			bool IsReady() const noexcept;

			auto operator co_await() const& noexcept;
			auto operator co_await() const&& noexcept;

			coroutine_handle Handle() const { return m_Coroutine; }
			coroutine_handle ExtractHandle() { return std::exchange(m_Coroutine, nullptr); }

		private:
			coroutine_handle m_Coroutine;
		};

	}

	template<typename T>
	using LazyTaskPromise = Internal::TaskPromise<T, std::suspend_always>;

	template<typename T>
	using EagerTaskPromise = Internal::TaskPromise<T, std::suspend_never>;

	template<typename T>
	using LazyTask = Internal::Task<T, LazyTaskPromise<T>>;

	template<typename T>
	using EagerTask = Internal::Task<T, EagerTaskPromise<T>>;

	template<typename T>
	using Task = LazyTask<T>;

}

namespace MElib::Async {

	namespace Internal {

		template<typename T, typename TInitalSupend>
		auto TaskPromise<T, TInitalSupend>::get_return_object() noexcept -> Task
		{
			return Task(std::coroutine_handle<TaskPromise>::from_promise(*this));
		}

		template<typename T, typename TPromise>
		struct Task<T, TPromise>::AwaitableBase
		{
			coroutine_handle m_Coroutine;

			AwaitableBase(coroutine_handle coroutine)
				: m_Coroutine(coroutine) {
			}

			bool await_ready() const noexcept { return !m_Coroutine || m_Coroutine.done(); }

			auto await_suspend(std::coroutine_handle<> awaiting) -> std::coroutine_handle<>
			{
				m_Coroutine.promise().SetContinuation(awaiting);
				return m_Coroutine;
			}
		};

		template<typename T, typename TPromise>
		Task<T, TPromise>::Task(coroutine_handle coroutine) noexcept
			: m_Coroutine(coroutine)
		{

		}

		template<typename T, typename TPromise>
		Task<T, TPromise>::Task(Task&& other) noexcept
			: m_Coroutine(std::exchange(other.m_Coroutine, nullptr))
		{

		}

		template<typename T, typename TPromise>
		Task<T, TPromise>::~Task()
		{
			if (m_Coroutine)
				m_Coroutine.destroy();
		}

		template<typename T, typename TPromise>
		bool Task<T, TPromise>::IsReady() const noexcept
		{
			return m_Coroutine == nullptr || m_Coroutine.done();
		}

		template<typename T, typename TPromise>
		auto Task<T, TPromise>::operator co_await() const& noexcept
		{
			struct Awaitable : public AwaitableBase
			{
				auto await_resume() -> decltype(auto) { return m_Coroutine.promise().Result(); }
			};

			return Awaitable(m_Coroutine);
		}

		template<typename T, typename TPromise>
		auto Task<T, TPromise>::operator co_await() const&& noexcept
		{
			struct Awaitable : public AwaitableBase
			{
				auto await_resume() -> decltype(auto) { return std::move(m_Coroutine.promise()).Result(); }
			};

			return Awaitable(m_Coroutine);
		}

	}

}
