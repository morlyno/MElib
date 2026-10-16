#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Delegate.h"
#include "MElib/Core/Ref.h"
#include "MElib/Core/RefCounter.h"

#include <mutex>
#include <condition_variable>
#include <future>

namespace MElib::Internal {

	template<typename T>
	struct Storage
	{
		alignas(T) uint8 m_Storage[sizeof(T)];

		void* Address() { return static_cast<void*>(m_Storage); }
		const void* Address() const { return static_cast<const void*>(m_Storage); }

		T* Pointer() { return static_cast<T*>(Address()); }
		const T* Pointer() const { return static_cast<const T*>(Address()); }
	};

	class AssosiatedObserver : public RefCounter
	{
	public:
		AssosiatedObserver()
			: m_Ready(false), m_Retrieved(false), m_Mutex(), m_Condition()
		{
		}

		virtual ~AssosiatedObserver() = default;

		AssosiatedObserver(const AssosiatedObserver&)            = delete;
		AssosiatedObserver& operator=(const AssosiatedObserver&) = delete;

		void Wait()
		{
			std::unique_lock lock(m_Mutex);
			while (!m_Ready)
				m_Condition.wait(lock);
		}

		bool IsReady() const
		{
			return m_Ready;
		}

	protected:
		bool m_Ready;
		bool m_Retrieved;

		std::mutex m_Mutex;
		std::condition_variable m_Condition;

		template<typename T>
		friend class AssosiatedState;
	};

	template<typename T>
	class AssosiatedState : public AssosiatedObserver
	{
	public:
		AssosiatedState()
			: AssosiatedObserver(), m_Result(), m_Continuation()
		{
		}

		virtual ~AssosiatedState()
		{
			if (m_Ready)
				m_Result.Pointer()->~T();
		}

		AssosiatedState(const AssosiatedState&) = delete;
		AssosiatedState& operator=(const AssosiatedState&) = delete;

		T& GetValue()
		{
			std::unique_lock lock(m_Mutex);
			if (m_Retrieved)
				throw std::future_error(std::future_errc::future_already_retrieved);

			if (m_Exception)
				std::rethrow_exception(m_Exception);

			m_Retrieved = true;
			while (!m_Ready)
				m_Condition.wait(lock);

			if (m_Exception)
				std::rethrow_exception(m_Exception);

			return *m_Result.Pointer();
		}

		void SetValue(const T& value)
		{
			std::unique_lock lock(m_Mutex);
			if (m_Ready || m_Exception)
				throw std::future_error(std::future_errc::promise_already_satisfied);

			new(m_Result.Address()) T(value);
			Notify(lock);
		}

		void SetValue(T&& value)
		{
			std::unique_lock lock(m_Mutex);
			if (m_Ready || m_Exception)
				throw std::future_error(std::future_errc::promise_already_satisfied);

			new(m_Result.Address()) T(std::move(value));
			Notify(lock);
		}

		void SetException(std::exception_ptr exception)
		{
			std::unique_lock lock(m_Mutex);
			if (m_Ready || m_Exception)
				throw std::future_error(std::future_errc::promise_already_satisfied);

			m_Exception = exception;
			Notify(lock);
		}

		template<typename TFunc>
		void SetContinuation(TFunc&& func)
		{
			std::unique_lock lock(m_Mutex);
			if (m_Retrieved || m_Continuation.IsBound())
				throw std::future_error(std::future_errc::future_already_retrieved);

			if (!m_Ready)
			{
				m_Continuation.Bind(std::forward<TFunc>(func));
				return;
			}

			// promise is already satisfied and continuation can be invoked immediately
			// OnReady is called with 'this' future so the mutex must be unlocked before
			lock.unlock();
			func(this);
		}

	private:
		void Notify(std::unique_lock<std::mutex>& lock)
		{
			m_Ready = true;
			m_Condition.notify_all();

			if (m_Continuation.IsBound())
			{
				lock.unlock();
				m_Continuation.Invoke(this);
				m_Continuation.Unbind();
			}
		}

	private:
		Storage<T> m_Result;
		std::exception_ptr m_Exception;
		Delegate<void(AssosiatedState*)> m_Continuation;
	};

	template<typename T>
	using StatePointer = Ref<AssosiatedState<T>>;

}
