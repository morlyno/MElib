#include "ThreadPool.h"

#include "MElib/Internal/MElibVerify.h"

namespace MElib::Async {

	////////////////////////////////////////////////////////////////////////////////////////////////////
	//// Schedule Awaiter //////////////////////////////////////////////////////////////////////////////
	////////////////////////////////////////////////////////////////////////////////////////////////////

	bool ThreadPool::ScheduleAwaiter::await_ready() const noexcept
	{
		return false;
	}

	void ThreadPool::ScheduleAwaiter::await_suspend(std::coroutine_handle<> handle)
	{
		if (!m_Pool.ScheduleCoroutine(handle))
			m_Pool.m_TaskCount.fetch_sub(1, std::memory_order::release);
	}

	ThreadPool::ScheduleAwaiter::ScheduleAwaiter(ThreadPool& pool)
		: m_Pool(pool)
	{

	}

	////////////////////////////////////////////////////////////////////////////////////////////////////
	//// Thread Pool ///////////////////////////////////////////////////////////////////////////////////
	////////////////////////////////////////////////////////////////////////////////////////////////////

	ThreadPool::ThreadPool(uint32 threadCount)
	{
		m_Threads.reserve(threadCount);
		for (uint32 i = 0; i < threadCount; i++)
			m_Threads.emplace_back(&ThreadPool::Worker, this, m_Stopper.get_token(), i);
	}

	ThreadPool::~ThreadPool()
	{
		Shutdown();
	}

	void ThreadPool::Shutdown()
	{
		if (m_Stopper.stop_requested())
			return;

		if (m_Stopper.stop_possible())
			m_Stopper.request_stop();

		m_WorkAvailable.notify_all();
		m_Threads.clear();
	}

	void ThreadPool::Submit(Task<void>&& task)
	{
		Resume(Internal::MakeSuspendedCoroutine(std::move(task)));
	}

	auto ThreadPool::Schedule() -> ScheduleAwaiter
	{
		m_TaskCount.fetch_add(1, std::memory_order::release);
		return ScheduleAwaiter(*this);
	}

	void ThreadPool::Resume(std::coroutine_handle<> coroutine)
	{
		m_TaskCount.fetch_add(1, std::memory_order::release);
		if (ScheduleCoroutine(coroutine))
			return;
		
		m_TaskCount.fetch_sub(1, std::memory_order::release);
	}

	bool ThreadPool::ScheduleCoroutine(std::coroutine_handle<> coroutine)
	{
		if (!coroutine || coroutine.done())
			return false;

		{
			std::scoped_lock lock(m_Mutex);
			m_Queue.push_back(coroutine);
		}

		m_WorkAvailable.notify_one();
		return true;
	}

	void ThreadPool::Worker(std::stop_token token, uint32_t index)
	{
		while (true)
		{
			std::unique_lock lock(m_Mutex);
			m_WorkAvailable.wait(lock, [&]() { return !m_Queue.empty() || (token.stop_requested() && m_TaskCount.load(std::memory_order::acquire) == 0); });

			if (m_Queue.empty())
			{
				if (token.stop_requested() && m_TaskCount.load(std::memory_order::acquire) == 0)
					break;
				continue;
			}

			auto handle = m_Queue.front();
			m_Queue.pop_front();
			lock.unlock();

			handle.resume();

			const auto countAfter = m_TaskCount.fetch_sub(1, std::memory_order::release);
			_MElib_VERIFY(countAfter > 0, "ThreadPool.m_TaskCount got decremented to ofter!");

			// wake up any still sleeping threads after the last task finished
			if (countAfter == 1)
				m_WorkAvailable.notify_all();
		}

	}

}
