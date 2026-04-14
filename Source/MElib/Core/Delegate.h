#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Ref.h"

#include <type_traits>

namespace MElib {

	namespace Internal {

		template<typename T, typename...>
		struct FunctionTraits;

		template<typename TReturn, typename... TArgs>
		struct FunctionTraits<TReturn(*)(TArgs...)>
		{
			using Return = TReturn;
			using Signature = TReturn(TArgs...);

			static constexpr bool IsMember = false;
			static constexpr bool IsConst = false;
		};

		template<typename TReturn, typename TClass, typename... TArgs>
		struct FunctionTraits<TReturn(TClass::*)(TArgs...)>
		{
			using Return = TReturn;
			using Class = TClass;
			using Signature = TReturn(TArgs...);

			static constexpr bool IsMember = true;
			static constexpr bool IsConst = false;
		};

		template<typename TReturn, typename TClass, typename... TArgs>
		struct FunctionTraits<TReturn(TClass::*)(TArgs...) const>
		{
			using Return = TReturn;
			using Class = TClass;
			using Signature = TReturn(TArgs...);

			static constexpr bool IsMember = true;
			static constexpr bool IsConst = true;
		};

		template<typename T, typename... TArgs>
		struct FunctionTraits : FunctionTraits<decltype(&T::operator())>
		{
		};

	}

	template<typename>
	class Delegate;
	class DelegateID;

	namespace Concepts {

		template<typename TFunc, typename TReturn, typename... TArgs>
		concept invocable_r = requires(TFunc && func, TArgs&&... args)
		{
			{ std::invoke(std::forward<TFunc>(func), std::forward<TArgs>(args)...) } -> std::same_as<TReturn>;
		};

	}

	template<typename TReturn, typename... TArgs>
	class Delegate<TReturn(TArgs...)>
	{
	private:
		using TObjectPtr = void*;
		using TInvokationStub = TReturn(*)(TObjectPtr, TArgs&&...);
		using TDestructorStub = void(*)(TObjectPtr);

		template<typename TCallable>
		static constexpr bool IsAllocated = sizeof(std::decay_t<TCallable>) > sizeof(TObjectPtr) || !std::invocable<const TCallable, TArgs...>;

	public:
		using Signature = TReturn(TArgs...);

		Delegate() = default;
		Delegate(Delegate&& other);
		Delegate& operator=(Delegate&& other);
		~Delegate();

		Delegate(const Delegate&)            = delete;
		Delegate& operator=(const Delegate&) = delete;

		template<auto TFunction>
			requires Concepts::invocable_r<decltype(TFunction), TReturn, TArgs...>
		void Bind();

		template<auto TFunction, typename TClass>
			requires Concepts::invocable_r<decltype(TFunction), TReturn, TClass*, TArgs...>
		void Bind(TClass* object);

		template<auto TFunction, typename TClass>
			requires Concepts::invocable_r<decltype(TFunction), TReturn, TClass*, TArgs...>
		void Bind(Ref<TClass> object);

		template<Concepts::invocable_r<TReturn, TArgs...> TCallable>
		void Bind(TCallable&& callable);

		void Unbind();
		TReturn Invoke(TArgs... args) const;
		TReturn operator()(TArgs... args) const { return Invoke(std::forward<TArgs>(args)...); }

		bool IsBound() const { return m_Stub != nullptr; }
		operator bool() const { return IsBound(); }

		DelegateID GetBoundID() const;

	private:
		template<auto TFunction>
		static TReturn FunctionStub(TObjectPtr object, TArgs&&... args)
		{
			using Traits = Internal::FunctionTraits<decltype(TFunction)>;
			if constexpr (Traits::IsMember && Traits::IsConst)
			{
				return (static_cast<const Traits::Class*>(object)->*TFunction)(std::forward<TArgs>(args)...);
			}
			else if constexpr (Traits::IsMember && !Traits::IsConst)
			{
				return (static_cast<Traits::Class*>(object)->*TFunction)(std::forward<TArgs>(args)...);
			}
			else if constexpr (!Traits::IsMember)
			{
				return TFunction(std::forward<TArgs>(args)...);
			}
			else
			{
				static_assert(false, "Unkown Function Type");
			}
		}

		template<typename TCallable>
		static TReturn CallableStub(TObjectPtr object, TArgs&&... args)
		{
			if constexpr (!IsAllocated<TCallable>)
			{
				auto& callable = reinterpret_cast<TCallable&>(object);
				return callable(std::forward<TArgs>(args)...);
			}
			else
			{
				auto* callable = static_cast<TCallable*>(object);
				return (*callable)(std::forward<TArgs>(args)...);
			}
		}

		template<typename TCallable>
		static void DestructorStub(TObjectPtr object)
		{
			if constexpr (!std::is_trivially_destructible_v<std::decay_t<TCallable>>)
			{
				if constexpr (IsAllocated<TCallable>)
					static_cast<TCallable*>(object)->~TCallable();
				else
					reinterpret_cast<TCallable&>(object).~TCallable();
			}

			if constexpr (IsAllocated<TCallable>)
			{
				operator delete(object);
			}
		}

	private:
		TObjectPtr m_Object = nullptr;
		TInvokationStub m_Stub = nullptr;

		TDestructorStub m_DestructorStub = nullptr;
	};

	class DelegateID
	{
	public:
		DelegateID(const void* stub, const void* object) : m_Stub(stub), m_Object(object) {}

		bool IsBound() const { return m_Stub != nullptr; }
		bool HasObject() const { return m_Object != nullptr; }

		bool operator==(const DelegateID& other) const { return m_Stub == other.m_Stub && m_Object == other.m_Object; }
		bool operator!=(const DelegateID& other) const { return !(*this == other); }

		template<typename TReturn, typename... TArgs>
		bool Equals(const Delegate<TReturn(TArgs...)>& delegate) const
		{
			return *this == delegate.GetBoundID();
		}

	private:
		const void* m_Stub = nullptr;
		const void* m_Object = nullptr;
	};

	template<auto TFunction>
	auto MakeDelegate()
	{
		using Traits = Internal::FunctionTraits<decltype(TFunction)>;

		Delegate<typename Traits::Signature> delegate;
		delegate.Bind<TFunction>();
		return delegate;
	}

	template<auto TFunction, typename TClass>
	auto MakeDelegate(TClass* object)
	{
		using Traits = Internal::FunctionTraits<decltype(TFunction)>;

		Delegate<typename Traits::Signature> delegate;
		delegate.Bind<TFunction>(object);
		return delegate;
	}

	template<auto TFunction, typename TClass>
	auto MakeDelegate(MElib::Ref<TClass> object)
	{
		using Traits = Internal::FunctionTraits<decltype(TFunction)>;

		Delegate<typename Traits::Signature> delegate;
		delegate.Bind<TFunction>(object);
		return delegate;
	}

	template<typename TCallable>
	auto MakeDelegate(TCallable&& callable)
	{
		using Traits = Internal::FunctionTraits<std::decay_t<TCallable>>;

		Delegate<typename Traits::Signature> delegate;
		delegate.Bind(std::forward<TCallable>(callable));
		return delegate;
	}

	template<typename TSignature, typename TCallable>
	auto MakeDelegate(TCallable&& callable)
	{
		Delegate<TSignature> delegate;
		delegate.Bind(std::forward<TCallable>(callable));
		return delegate;
	}

}

namespace MElib {

	template<typename TReturn, typename... TArgs>
	MElib::Delegate<TReturn(TArgs... )>::~Delegate()
	{
		Unbind();
	}

	template<typename TReturn, typename... TArgs>
	MElib::Delegate<TReturn(TArgs... )>::Delegate(Delegate&& other)
		:
		m_Object(std::exchange(other.m_Object, nullptr)),
		m_Stub(std::exchange(other.m_Stub, nullptr)),
		m_DestructorStub(std::exchange(other.m_DestructorStub, nullptr))
	{
	}

	template<typename TReturn, typename... TArgs>
	MElib::Delegate<TReturn(TArgs...)>& MElib::Delegate<TReturn(TArgs...)>::operator=(Delegate&& other)
	{
		if (this == std::addressof(other))
			return *this;

		Unbind();
		m_Object         = std::exchange(other.m_Object,         nullptr);
		m_Stub           = std::exchange(other.m_Stub,           nullptr);
		m_DestructorStub = std::exchange(other.m_DestructorStub, nullptr);
		return *this;
	}

	template<typename TReturn, typename... TArgs>
	template<auto TFunction>
		requires Concepts::invocable_r<decltype(TFunction), TReturn, TArgs...>
	void Delegate<TReturn(TArgs...)>::Bind()
	{
		Unbind();
		m_Object = nullptr;
		m_Stub = FunctionStub<TFunction>;
	}

	template<typename TReturn, typename... TArgs>
	template<auto TFunction, typename TClass>
		requires Concepts::invocable_r<decltype(TFunction), TReturn, TClass*, TArgs...>
	void Delegate<TReturn(TArgs...)>::Bind(TClass* object)
	{
		Unbind();
		m_Object = object;
		m_Stub = FunctionStub<TFunction>;
	}

	template<typename TReturn, typename... TArgs>
	template<auto TFunction, typename TClass>
		requires Concepts::invocable_r<decltype(TFunction), TReturn, TClass*, TArgs...>
	void Delegate<TReturn(TArgs...)>::Bind(Ref<TClass> object)
	{
		Unbind();
		m_Object = object.Detach();
		m_Stub = FunctionStub<TFunction>;
		m_DestructorStub = [](TObjectPtr object)
		{
			Ref<TClass> ref;
			ref.Attach(static_cast<TClass*>(object));
		};
	}

	template<typename TReturn, typename... TArgs>
	template<Concepts::invocable_r<TReturn, TArgs...> TCallable>
	void Delegate<TReturn(TArgs...)>::Bind(TCallable&& callable)
	{
		Unbind();

		using CallableType = std::decay_t<TCallable>;

		if constexpr (!std::is_trivially_destructible_v<CallableType> || IsAllocated<TCallable>)
			m_DestructorStub = DestructorStub<CallableType>;

		if constexpr (!IsAllocated<TCallable>)
		{
			m_Stub = CallableStub<CallableType>;
			new (&m_Object) CallableType(std::forward<TCallable>(callable));
			return;
		}

		void* storage = operator new(sizeof(CallableType));
		new (storage) CallableType(std::forward<TCallable>(callable));

		m_Object = storage;
		m_Stub = CallableStub<CallableType>;
	}

	template<typename TReturn, typename... TArgs>
	void Delegate<TReturn(TArgs...)>::Unbind()
	{
		if (m_DestructorStub)
			std::invoke(m_DestructorStub, m_Object);

		m_DestructorStub = nullptr;
		m_Stub = nullptr;
		m_Object = nullptr;
	}

	template<typename TReturn, typename... TArgs>
	TReturn Delegate<TReturn(TArgs...)>::Invoke(TArgs... args) const
	{
		return std::invoke(m_Stub, m_Object, std::forward<TArgs>(args)...);
	}

	template<typename TReturn, typename... TArgs>
	DelegateID Delegate<TReturn(TArgs...)>::GetBoundID() const
	{
		return DelegateID(m_Stub, m_Object);
	}

}
