#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Concepts.h"

#include <variant>
#include <stdexcept>

namespace MElib::Async {

	namespace Internal {

		template<typename T>
		class PromiseResult
		{
		public:
			template<Concepts::convertible_to<T> U>
			void return_value(U&& value) noexcept(std::is_nothrow_constructible_v<T, U&&>)
			{
				m_Storage.emplace<T>(std::forward<U>(value));
			}

			void unhandled_exception() noexcept
			{
				m_Storage.emplace<std::exception_ptr>(std::current_exception());
			}
			
			auto Result() &      -> T&       { return GetResult(); }
			auto Result() const& -> const T& { return GetResult(); }
			auto Result() &&     -> T        { return std::move(GetResult()); }

		protected:
			template<typename Self>
			auto GetResult(this Self&& self) -> decltype(auto)
			{
				if (auto exception = std::get_if<std::exception_ptr>(&self.m_Storage))
					std::rethrow_exception(*exception);

				if (std::holds_alternative<std::monostate>(self.m_Storage))
					throw std::runtime_error("Return value was never set");

				return std::get<T>(std::forward<Self>(self).m_Storage);
			}

		protected:
			std::variant<std::monostate, T, std::exception_ptr> m_Storage;
		};

		template<typename T>
		class PromiseResult<T&>
		{
		public:
			template<typename U>
				requires Concepts::convertible_to<U&&, T&>
			void return_value(U&& value) noexcept
			{
				m_Storage.emplace<T*>(std::addressof(static_cast<T&>(value)));
			}

			void unhandled_exception() noexcept
			{
				m_Storage.emplace<std::exception_ptr>(std::current_exception());
			}
			
			auto Result() -> T&
			{
				if (auto exception = std::get_if<std::exception_ptr>(&m_Storage))
					std::rethrow_exception(*exception);

				if (std::holds_alternative<std::monostate>(m_Storage))
					throw std::runtime_error("Return value was never set");

				return *std::get<T*>(m_Storage);
			}

		protected:
			std::variant<std::monostate, T*, std::exception_ptr> m_Storage;
		};

		template<>
		class PromiseResult<void>
		{
		public:
			void return_void() noexcept {}

			void unhandled_exception() noexcept
			{
				m_Exception = std::current_exception();
			}

			void Result()
			{
				if (m_Exception)
					std::rethrow_exception(m_Exception);
			}

		private:
			std::exception_ptr m_Exception;
		};

	}

}
