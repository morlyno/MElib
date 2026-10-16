#pragma once

#include "MElib/Core/Core.h"
#include "MElib/Core/Concepts.h"

#include <atomic>

#define ME_REF_TRACK_ALIVE_INSTANCES 1
//#define ME_ENABLE_WEAK_OPERATORS

static_assert(ME_REF_TRACK_ALIVE_INSTANCES);

namespace MElib {

	template<typename T>
	class Ref;

	namespace Concepts {

		template<typename T>
		concept RefCountable = requires(std::remove_pointer_t<T>& t)
		{
			{ t.GetRefCount() } -> Concepts::same_as<uint64>;
			{ t.IncreaseRef() } -> Concepts::same_as<uint64>;
			{ t.DecreaseRef() } -> Concepts::same_as<uint64>;
		};

		template<typename T>
		concept ControlBlock = requires(std::remove_pointer_t<T>& t)
		{
			{ t.GetRefCount() } -> Concepts::same_as<uint64>;
			{ t.IncreaseRef() } -> Concepts::same_as<uint64>;
			{ t.DecreaseRef() } -> Concepts::same_as<uint64>;
			{ t.IncreaseWeakRef() } -> Concepts::same_as<uint64>;
			{ t.DecreaseWeakRef() } -> Concepts::same_as<uint64>;
			{ t.GetInstance() } -> Concepts::pointer;
		};

		template<typename T>
		concept WeakCountable = RefCountable<T> && requires(std::remove_pointer_t<T>& t)
		{
			{ t.GetControlBlock() } -> Concepts::ControlBlock;
			{ Concepts::ControlBlock<typename T::ControlBlock> };
		};

		template<typename T, typename TBase = T>
		concept RefObject = RefCountable<T> && derived_from<std::remove_pointer_t<T>, std::remove_pointer_t<TBase>>;

		template<typename TRef, typename TBase = typename TypeTraits::template_parameter_at<TRef, 0>>
		concept Ref = TypeTraits::is_same_template<TRef, MElib::Ref<TBase>>::value &&
					  RefObject<typename TypeTraits::template_parameter_at<TRef, 0>, TBase>;

	}

	template<typename T>
	class Ref
	{
	public:
		Ref(std::nullptr_t = nullptr);
		Ref(Concepts::RefObject<T> auto* instance);
		Ref(Concepts::Ref<T> auto const& other);
		Ref(Concepts::Ref<T> auto&& other);
		Ref(const Ref& other);
		Ref& operator=(std::nullptr_t);
		Ref& operator=(Concepts::Ref<T> auto const& other);
		Ref& operator=(Concepts::Ref<T> auto&& other);
		Ref& operator=(const Ref& other);

		~Ref();

		void Release();
		void Swap(Ref<T>& other);

		T* operator->() const;
		T& operator*() const;
		operator bool() const;

		bool operator==(std::nullptr_t) const;
		bool operator!=(std::nullptr_t) const;
		bool operator==(Ref other) const;
		bool operator!=(Ref other) const;

		T* Raw();
		const T* Raw() const;

		T* Detach();
		void Attach(T* instance) requires Concepts::RefCountable<T>;

		template<Concepts::RefCountable TTo>
			requires std::is_base_of_v<T, TTo> || std::is_base_of_v<TTo, T>
		Ref<TTo> As() const;
		
		template<Concepts::RefCountable TTo>
			requires std::is_base_of_v<T, TTo> || std::is_base_of_v<TTo, T>
		Ref<TTo> AsChecked() const;

		template<typename... TArgs>
		static Ref Create(TArgs&&... args) requires Concepts::RefCountable<T>;

	private:
		void IncreaseRef();
		void DecreaseRef();

		void AssignSave(const Ref& other);
		void AssignSave(Ref&& other);

	private:
		T* m_Instance;

		template<typename TOther>
		friend class Ref;
	};

	template<typename T>
	class Weak
	{
	public:
		Weak(std::nullptr_t = nullptr);
		Weak(Concepts::Ref<T> auto ref);
		Weak(Concepts::RefObject<T> auto* instance);

		Weak(const Weak& other);
		Weak(Weak&& other);
		Weak& operator=(const Weak& other);
		Weak& operator=(Weak&& other);
		Weak& operator=(std::nullptr_t);
		~Weak();

		Ref<T> Lock() const;

		bool Expired() const;
		bool Alive() const;
		operator bool() const;

#ifdef ME_ENABLE_WEAK_OPERATORS
		T* operator->() const { return GetRef().operator->(); }
		T& operator*() const { return GetRef().operator*(); }
#endif

	private:
		void IncreaseWeakRef();
		void DecreaseWeakRef();

		void AssignSave(const Weak& other);
		void AssignSave(Weak&& other);
		void Construct(T* instance);

	private:
		T::ControlBlock* m_ControlBlock;
	};

}

///////////////////////////////////////////////////////////////////////////////////////////////////
//// Template Implementation //////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

namespace MElib {

	///////////////////////////////////////////////////////////////////////////////////////////////////
	//// Ref Implementation ///////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////////

	template<typename T>
	MElib::Ref<T>::Ref(std::nullptr_t)
		: m_Instance(nullptr)
	{
	}

	template<typename T>
	Ref<T>::Ref(Concepts::RefObject<T> auto* instance)
	{
		m_Instance = instance;
		IncreaseRef();
	}

	template<typename T>
	MElib::Ref<T>::Ref(Concepts::Ref<T> auto const& other)
	{
		m_Instance = other.m_Instance;
		IncreaseRef();
	}

	template<typename T>
	Ref<T>::Ref(Concepts::Ref<T> auto&& other)
	{
		m_Instance = other.m_Instance;
		other.m_Instance = nullptr;
	}

	template<typename T>
	Ref<T>::Ref(const Ref& other)
	{
		m_Instance = other.m_Instance;
		IncreaseRef();
	}

	template<typename T>
	Ref<T>& Ref<T>::operator=(std::nullptr_t)
	{
		DecreaseRef();
		m_Instance = nullptr;
		return *this;
	}

	template<typename T>
	Ref<T>& Ref<T>::operator=(Concepts::Ref<T> auto const& other)
	{
		AssignSave(other);
		return *this;
	}

	template<typename T>
	Ref<T>& Ref<T>::operator=(Concepts::Ref<T> auto&& other)
	{
		AssignSave(std::move(other));
		return *this;
	}

	template<typename T>
	Ref<T>& Ref<T>::operator=(const Ref& other)
	{
		AssignSave(other);
		return *this;
	}

	template<typename T>
	Ref<T>::~Ref()
	{
		DecreaseRef();
	}

	template<typename T>
	void Ref<T>::Release()
	{
		DecreaseRef();
		m_Instance = nullptr;
	}

	template<typename T>
	void Ref<T>::Swap(Ref<T>& other)
	{
		std::swap(m_Instance, other.m_Instance);
	}

	template<typename T>
	T* Ref<T>::operator->() const
	{
		return m_Instance;
	}

	template<typename T>
	T& Ref<T>::operator*() const
	{
		return *m_Instance;
	}

	template<typename T>
	Ref<T>::operator bool() const
	{
		return m_Instance != nullptr;
	}

	template<typename T>
	bool Ref<T>::operator==(std::nullptr_t) const
	{
		return m_Instance == nullptr;
	}

	template<typename T>
	bool Ref<T>::operator!=(std::nullptr_t) const
	{
		return m_Instance != nullptr;
	}

	template<typename T>
	bool Ref<T>::operator==(Ref other) const
	{
		return m_Instance == other.m_Instance;
	}

	template<typename T>
	bool Ref<T>::operator!=(Ref other) const
	{
		return m_Instance != other.m_Instance;
	}

	template<typename T>
	T* Ref<T>::Raw()
	{
		return m_Instance;
	}

	template<typename T>
	const T* Ref<T>::Raw() const
	{
		return m_Instance;
	}

	template<typename T>
	T* Ref<T>::Detach()
	{
		T* temp = m_Instance;
		m_Instance = nullptr;
		return temp;
	}

	template<typename T>
	void Ref<T>::Attach(T* instance) requires Concepts::RefCountable<T>
	{
		DecreaseRef();
		m_Instance = instance;
	}

	template<typename T>
	template<Concepts::RefCountable TTo>
		requires std::is_base_of_v<T, TTo> || std::is_base_of_v<TTo, T>
	Ref<TTo> Ref<T>::As() const
	{
		return static_cast<TTo*>(m_Instance);
	}

	template<typename T>
	template<Concepts::RefCountable TTo>
		requires std::is_base_of_v<T, TTo> || std::is_base_of_v<TTo, T>
	Ref<TTo> Ref<T>::AsChecked() const
	{
		return dynamic_cast<TTo*>(m_Instance);
	}

	template<typename T>
	template<typename... TArgs>
	Ref<T> Ref<T>::Create(TArgs&&... args) requires Concepts::RefCountable<T>
	{
		if constexpr (Concepts::WeakCountable<T>)
		{
			using CB = typename T::ControlBlock;
			using Alloc = typename CB::template Allocation<T>;
			
			auto* alloc = new Alloc(std::forward<TArgs>(args)...);
			return alloc->GetObject();
		}
		else
		{
			return new T(std::forward<TArgs>(args)...);
		}
	}

	template<typename T>
	void Ref<T>::IncreaseRef()
	{
		if (m_Instance)
		{
			m_Instance->IncreaseRef();
		}
	}

	template<typename T>
	void Ref<T>::DecreaseRef()
	{
		if (m_Instance && m_Instance->DecreaseRef() == 0)
		{
			m_Instance = nullptr;
		}
	}

	template<typename T>
	void Ref<T>::AssignSave(const Ref& other)
	{
		if (this == std::addressof(other))
			return;

		DecreaseRef();
		m_Instance = other.m_Instance;
		IncreaseRef();
	}

	template<typename T>
	void Ref<T>::AssignSave(Ref&& other)
	{
		if (this == std::addressof(other))
			return;

		DecreaseRef();
		m_Instance = other.m_Instance;
		other.m_Instance = nullptr;
	}


	///////////////////////////////////////////////////////////////////////////////////////////////////
	//// Weak Implementation //////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////////

	template<typename T>
	Weak<T>::Weak(std::nullptr_t)
		: m_ControlBlock(nullptr)
	{
	}

	template<typename T>
	Weak<T>::Weak(Concepts::Ref<T> auto ref)
	{
		Construct(ref.Raw());
	}

	template<typename T>
	Weak<T>::Weak(Concepts::RefObject<T> auto* instance)
	{
		Construct(instance);
	}

	template<typename T>
	Weak<T>::Weak(const Weak& other)
	{
		m_ControlBlock = other.m_ControlBlock;
		IncreaseWeakRef();
	}

	template<typename T>
	Weak<T>::Weak(Weak&& other)
	{
		m_ControlBlock = other.m_ControlBlock;
		other.m_ControlBlock = nullptr;
	}

	template<typename T>
	Weak<T>& Weak<T>::operator=(const Weak& other)
	{
		AssignSave(other);
		return *this;
	}

	template<typename T>
	Weak<T>& Weak<T>::operator=(Weak&& other)
	{
		AssignSave(std::move(other));
		return *this;
	}

	template<typename T>
	Weak<T>& Weak<T>::operator=(std::nullptr_t)
	{
		DecreaseWeakRef();
		m_ControlBlock = nullptr;
		return *this;
	}

	template<typename T>
	MElib::Weak<T>::~Weak()
	{
		DecreaseWeakRef();
	}

	template<typename T>
	Ref<T> Weak<T>::Lock() const
	{
		if (!m_ControlBlock || m_ControlBlock->GetRefCount() == 0)
			return nullptr;
		return static_cast<T*>(m_ControlBlock->GetInstance());
	}

	template<typename T>
	bool Weak<T>::Expired() const
	{
		if (!m_ControlBlock)
			return true;

		return m_ControlBlock->GetRefCount() == 0;
	}

	template<typename T>
	bool Weak<T>::Alive() const
	{
		return !Expired();
	}

	template<typename T>
	Weak<T>::operator bool() const
	{
		return Alive();
	}

	template<typename T>
	void Weak<T>::IncreaseWeakRef()
	{
		if (m_ControlBlock)
		{
			m_ControlBlock->IncreaseWeakRef();
		}
	}

	template<typename T>
	void Weak<T>::DecreaseWeakRef()
	{
		if (m_ControlBlock && m_ControlBlock->DecreaseWeakRef() == 0)
		{
			m_ControlBlock = nullptr;
		}
	}

	template<typename T>
	void Weak<T>::AssignSave(const Weak& other)
	{
		if (this == std::addressof(other))
			return;

		DecreaseWeakRef();
		m_ControlBlock = other.m_ControlBlock;
		IncreaseWeakRef();
	}

	template<typename T>
	void Weak<T>::AssignSave(Weak&& other)
	{
		if (this == std::addressof(other))
			return;

		DecreaseWeakRef();
		m_ControlBlock = other.m_ControlBlock;
		other.m_ControlBlock = nullptr;
	}

	template<typename T>
	void Weak<T>::Construct(T* instance)
	{
		if (instance)
		{
			m_ControlBlock = instance->GetControlBlock();
			m_ControlBlock->IncreaseWeakRef();
		}
	}

}
