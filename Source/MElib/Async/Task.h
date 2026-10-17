
#include "MElib/Core/Core.h"
#include "MElib/Core/Concepts.h"

#include "MElib/Async/PromiseResult.h"

#include <coroutine>
#include <variant>
#include <stdexcept>

namespace MElib::Async {

	template<typename T>
	class Task;

	namespace Internal {

		template<typename T>
		class TaskPromise : public PromiseResult<T>
		{
		public:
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

			auto get_return_object() noexcept -> Task<T>;
			auto initial_suspend() const noexcept -> std::suspend_always { return {}; }
			auto final_suspend() const noexcept -> FinalSuspend { return {}; }

			void SetContinuation(std::coroutine_handle<> coroutine)
			{
				m_Continuation = coroutine;
			}

		protected:
			std::coroutine_handle<> m_Continuation;

		};

	}

	template<typename T>
	class [[nodiscard]] Task
	{
	public:
		using value_type = T;
		using promise_type = Internal::TaskPromise<T>;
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

	private:
		coroutine_handle m_Coroutine;
	};

}

namespace MElib::Async {

	namespace Internal {

		template<typename T>
		auto TaskPromise<T>::get_return_object() noexcept -> Task<T>
		{
			return Task<T>(std::coroutine_handle<TaskPromise>::from_promise(*this));
		}

	}

	template<typename T>
	struct Task<T>::AwaitableBase
	{
		coroutine_handle m_Coroutine;

		AwaitableBase(coroutine_handle coroutine)
			: m_Coroutine(coroutine) {}

		bool await_ready() const noexcept { return !m_Coroutine || m_Coroutine.done(); }

		auto await_suspend(std::coroutine_handle<> awaiting) -> std::coroutine_handle<>
		{
			m_Coroutine.promise().SetContinuation(awaiting);
			return m_Coroutine;
		}
	};

	template<typename T>
	Task<T>::Task(coroutine_handle coroutine) noexcept
		: m_Coroutine(coroutine)
	{

	}

	template<typename T>
	Task<T>::Task(Task&& other) noexcept
		: m_Coroutine(std::exchange(other.m_Coroutine, nullptr))
	{

	}

	template<typename T>
	Task<T>::~Task()
	{
		if (m_Coroutine)
			m_Coroutine.destroy();
	}

	template<typename T>
	auto Task<T>::operator co_await() const& noexcept
	{
		struct Awaitable : public AwaitableBase
		{
			auto await_resume() -> decltype(auto) { return m_Coroutine.promise().Result(); }
		};

		return Awaitable(m_Coroutine);
	}

	template<typename T>
	auto Task<T>::operator co_await() const&& noexcept
	{
		struct Awaitable : public AwaitableBase
		{
			auto await_resume() -> decltype(auto) { return std::move(m_Coroutine.promise()).Result(); }
		};

		return Awaitable(m_Coroutine);
	}

}
