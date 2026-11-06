#include "Event.h"

namespace MElib::Async {

	bool Event::Awaiter::await_ready() const noexcept
	{
		return m_Event.IsSet();
	}

	bool Event::Awaiter::await_suspend(std::coroutine_handle<> awaitingCoroutine) noexcept
	{
		m_AwaitingCoroutine = awaitingCoroutine;

		auto state = m_Event.m_State.load(std::memory_order::acquire);

		do
		{
			if (state == &m_Event)
				return false; // event set, resume coroutine immediately

			m_Next = static_cast<Awaiter*>(state);
		} // loop when m_State changed, otherwise store this
		while (!m_Event.m_State.compare_exchange_weak(state, this, std::memory_order::release, std::memory_order::acquire));

		return true;
	}

	Event::Awaiter::Awaiter(Event& event)
		: m_Event(event)
	{

	}

	Event::Event(bool initiallySet, bool autoReset)
		: m_State(initiallySet ? this : nullptr), m_AutoReset(autoReset)
	{

	}

	Event::~Event()
	{

	}

	bool Event::IsSet() const
	{
		return m_State.load(std::memory_order::acquire) == this;
	}

	void Event::Reset()
	{
		void* setState = this;
		m_State.compare_exchange_strong(setState, nullptr, std::memory_order::relaxed);
	}

	void Event::Set()
	{
		SetAndResume([](std::coroutine_handle<> handle, void*)
		{
			handle.resume();
		});
	}

	auto Event::operator co_await() -> Awaiter
	{
		return Awaiter(*this);
	}

	void Event::SetAndResume(void(*resumer)(std::coroutine_handle<>, void*), void* ptr)
	{
		auto awaiter = static_cast<Awaiter*>(m_State.exchange(m_AutoReset ? nullptr : this, std::memory_order::release));

		while (awaiter)
		{
			auto next = awaiter->m_Next;
			resumer(awaiter->m_AwaitingCoroutine, ptr);
			awaiter = next;
		}
	}

}
