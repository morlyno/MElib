#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Ref.h"

#include "MElib/Threading/AssosiatedState.h"

#include <coroutine>
#include <future>

namespace MElib {

	template<typename T>
	class Future;

	template<typename T>
	class Promise;

	struct NullPromiseTag {};
	static constexpr NullPromiseTag NullPromise{};

	// #todo #future MElib.FutureError

	namespace Internal {

		template<typename T>
		class Promise
		{
		public:
			static_assert(!std::is_array_v<T>&& std::is_object_v<T>&& std::is_destructible_v<T>);

			Promise(StatePointer<T> state) : m_State(std::move(state)) {}
			Promise(Promise&&) = default;
			Promise& operator=(Promise&&) = default;

			bool Valid() const { return m_State != nullptr; }
			bool IsReady() const { return Valid() && m_State->IsReady(); }

			AssosiatedState<T>& GetSetState()
			{
				if (!m_State)
					throw std::future_error(std::future_errc::no_state);

				return *m_State;
			}

			StatePointer<T> GetFutureState()
			{
				if (!m_State)
					throw std::future_error(std::future_errc::no_state);

				if (m_FutureRetrieved)
					throw std::future_error(std::future_errc::future_already_retrieved);

				m_FutureRetrieved = true;
				return m_State;
			}

		private:
			StatePointer<T> m_State;
			bool m_FutureRetrieved = false;
		};

		template<typename T>
		class Future
		{
		public:
			Future()                      = default;
			Future(StatePointer<T> state) : m_State(state) {}
			Future(Future&&)              = default;
			Future& operator=(Future&&)   = default;

			bool Valid() const            { return m_State != nullptr; }
			bool IsReady() const          { return Valid() && m_State->IsReady(); }
			auto ResetAnd()               { return std::move(*this); }
			void Reset()                  { m_State = nullptr; }
			StatePointer<T> State() const { return m_State; }

			void Wait()
			{
				if (!Valid())
					throw std::future_error(std::future_errc::no_state);

				m_State->Wait();
			}

			T& Get()
			{
				if (!Valid())
					throw std::future_error(std::future_errc::no_state);

				return m_State->GetValue();
			}

			template<std::invocable<AssosiatedState<T>*> TFunc>
			auto SetContinuation(TFunc&& func)
			{
				if (!Valid())
					throw std::future_error(std::future_errc::no_state);

				m_State->SetContinuation(std::move(func));
			}

		private:
			StatePointer<T> m_State;
		};

	}

	class Waitable
	{
	public:
		Waitable(Ref<Internal::AssosiatedObserver> observer)
			: m_Observer(observer) {}

		void Wait()          {        m_Observer->Wait(); }
		bool IsReady() const { return m_Observer->IsReady(); }

	private:
		Ref<Internal::AssosiatedObserver> m_Observer;
	};

	template<typename T>
	class Future
	{
	public:
		Future()                                = default;
		Future(Internal::StatePointer<T> state) : m_Future(state) {}
		Future(Future&&)                        = default;
		Future& operator=(Future&&)             = default;

		bool Valid()   const { return m_Future.Valid(); }
		bool IsReady() const { return m_Future.IsReady(); }
		void Wait()          {        m_Future.Wait(); }
		T    Get()           { return m_Future.ResetAnd().Get(); }
		auto GetWaitable()   { return Waitable(m_Future.State()); }

		template<std::invocable<Future<T>> TFunc>
		auto OnReady(TFunc&& func) -> Waitable
		{
			m_Future.SetContinuation([f = std::move(func)](Internal::AssosiatedState<T>* state) { f(Future<T>(state)); });
			return Waitable(m_Future.ResetAnd().State());
		}

	private:
		Internal::Future<T> m_Future;
	};

	template<typename T>
	class Future<T&>
	{
	public:
		Future()                                 = default;
		Future(Internal::StatePointer<T*> state) : m_Future(state) {}
		Future(Future&&)                         = default;
		Future& operator=(Future&&)              = default;
		
		bool Valid()   const { return m_Future.Valid(); }
		bool IsReady() const { return m_Future.IsReady(); }
		void Wait()          {        m_Future.Wait(); }
		T&   Get()           { return *m_Future.ResetAnd().Get(); }
		auto GetWaitable()   { return Waitable(m_Future.State()); }

		template<std::invocable<Future<T&>> TFunc>
		auto OnReady(TFunc&& func) -> Waitable
		{
			m_Future.SetContinuation([f = std::move(func)](Internal::AssosiatedState<T*>* state) { f(Future<T&>(state)); });
			return Waitable(m_Future.ResetAnd().State());
		}

	private:
		Internal::Future<T*> m_Future;
	};

	template<>
	class Future<void>
	{
	public:
		Future()                                  = default;
		Future(Internal::StatePointer<int> state) : m_Future(state) {}
		Future(Future&&)                          = default;
		Future& operator=(Future&&)               = default;
		
		bool Valid()   const { return m_Future.Valid(); }
		bool IsReady() const { return m_Future.IsReady(); }
		void Wait()          {        m_Future.Wait(); }
		void Get()           {        m_Future.ResetAnd().Get(); }
		auto GetWaitable()   { return Waitable(m_Future.State()); }

		template<std::invocable<Future<void>> TFunc>
		auto OnReady(TFunc&& func) -> Waitable
		{
			m_Future.SetContinuation([f = std::move(func)](Internal::AssosiatedState<int>* state) { f(Future<void>(state)); });
			return Waitable(m_Future.ResetAnd().State());
		}

	private:
		Internal::Future<int> m_Future;
	};

	template<typename T>
	class Promise
	{
	public:
		Promise()                           : m_Promise(Internal::StatePointer<T>::Create()) {}
		Promise(NullPromiseTag)             : m_Promise(nullptr) {}
		Promise(Promise&&)                  = default;
		Promise& operator=(Promise&& other) = default;

		Future<T> GetFuture()               { return Future<T>(m_Promise.GetFutureState()); }
		void Set(const T& value)            { m_Promise.GetSetState().SetValue(value); }
		void Set(T&& value)                 { m_Promise.GetSetState().SetValue(std::forward<T>(value)); }

		void SetException(std::exception_ptr exception) { m_Promise.GetSetState().SetException(exception); }

	public:
		Internal::Promise<T> m_Promise;
	};

	template<typename T>
	class Promise<T&>
	{
	public:
		Promise()                           : m_Promise(Internal::StatePointer<T*>::Create()) {}
		Promise(NullPromiseTag)             : m_Promise(nullptr) {}
		Promise(Promise&&)                  = default;
		Promise& operator=(Promise&& other) = default;

		Future<T&> GetFuture()              { return Future<T&>(m_Promise.GetFutureState()); }
		void Set(T& value)                  { m_Promise.GetSetState().SetValue(std::addressof(value)); }

		void SetException(std::exception_ptr exception) { m_Promise.GetSetState().SetException(exception); }

	private:
		Internal::Promise<T*> m_Promise;
	};

	template<>
	class Promise<void>
	{
	public:
		Promise()                           : m_Promise(Internal::StatePointer<int>::Create()) {}
		Promise(NullPromiseTag)             : m_Promise(nullptr) {}
		Promise(Promise&&)                  = default;
		Promise& operator=(Promise&& other) = default;

		Future<void> GetFuture()            { return Future<void>(m_Promise.GetFutureState()); }
		void Set()                          { m_Promise.GetSetState().SetValue(1); }

		void SetException(std::exception_ptr exception) { m_Promise.GetSetState().SetException(exception); }

	private:
		Internal::Promise<int> m_Promise;
	};

}

template<typename T, typename... TArgs>
struct std::coroutine_traits<MElib::Future<T>, TArgs...>
{
	struct promise_type
	{
		MElib::Promise<T> m_Promise;

		MElib::Future<T> get_return_object() { return m_Promise.GetFuture(); }
		std::suspend_never initial_suspend() const noexcept { return {}; }
		std::suspend_never final_suspend() const noexcept { return {}; }

		template<typename U>
		void return_value(U&& value)
		{
			m_Promise.Set(std::forward<U>(value));
		}

		void unhandled_exception()
		{
			m_Promise.SetException(std::current_exception());
		}

	};
};

template<typename... TArgs>
struct std::coroutine_traits<MElib::Future<void>, TArgs...>
{
	struct promise_type
	{
		MElib::Promise<void> m_Promise;

		MElib::Future<void> get_return_object() { return m_Promise.GetFuture(); }
		std::suspend_never initial_suspend() const noexcept { return {}; }
		std::suspend_never final_suspend() const noexcept { return {}; }

		void return_void()
		{
			m_Promise.Set();
		}

		void unhandled_exception()
		{
			m_Promise.SetException(std::current_exception());
		}

	};
};
