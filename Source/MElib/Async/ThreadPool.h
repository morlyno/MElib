#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Concepts.h"

#include "MElib/Async/Concepts.h"
#include "MElib/Async/Task.h"
#include "MElib/Async/Internal/SimpleSuspendedCoroutine.h"

#include <atomic>
#include <condition_variable>
#include <coroutine>
#include <deque>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

namespace MElib::Async {

	class ThreadPool
	{
	private:
		struct ScheduleAwaiter
		{
			bool await_ready() const noexcept;
			void await_suspend(std::coroutine_handle<> handle);
			void await_resume() const noexcept {}

			ScheduleAwaiter(ThreadPool& pool);

		private:
			ThreadPool& m_Pool;
		};

	public:
		ThreadPool(uint32 threadCount);
		~ThreadPool();

		void Shutdown();

		template<typename Return>
		auto Schedule(Task<Return> task) -> Task<Return>;
		auto Schedule() -> ScheduleAwaiter;

		void Submit(Task<void>&& task);

		template<typename Function, typename... Args>
			requires (Concepts::invocable_r<Function, void, Args...> || Concepts::VoidAwaitable<std::invoke_result_t<Function, Args...>>)
		void Submit(Function&& function, Args&&... args);

		void Resume(std::coroutine_handle<> coroutine);

	private:
		bool ScheduleCoroutine(std::coroutine_handle<> coroutine);
		void Worker(std::stop_token token, uint32_t index);

	private:
		std::atomic<size_t> m_TaskCount = 0;
		std::deque<std::coroutine_handle<>> m_Queue;

		std::mutex m_Mutex;
		std::condition_variable m_WorkAvailable;

		std::vector<std::jthread> m_Threads;
		std::stop_source m_Stopper;
	};

}

namespace MElib::Async {

	template<typename Return>
	auto ThreadPool::Schedule(Task<Return> task) -> Task<Return>
	{
		co_await Schedule();
		co_return co_await task;
	}

	template<typename Function, typename... Args>
		requires (Concepts::invocable_r<Function, void, Args...> || Concepts::VoidAwaitable<std::invoke_result_t<Function, Args...>>)
	void ThreadPool::Submit(Function&& function, Args&&... args)
	{
		Resume(Internal::MakeSuspendedCoroutine(TypeTraits::function_args_pack<std::remove_cvref_t<Function>>{}, std::forward<Function>(function), std::forward<Args>(args)...));
	}

}
