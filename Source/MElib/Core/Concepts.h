#pragma once

#include "MElib/Core/Core.h"

#include <type_traits>
#include <concepts>
#include <tuple>

namespace MElib {

	namespace TypeTraits
	{
		template<typename T1, typename T2>
		struct is_same_template : std::is_same<T1, T2> {};

		template<template<typename...> typename T, typename T1, typename T2>
		struct is_same_template<T<T1>, T<T2>> : std::true_type {};

		template <class T, template <class...> class Template>
		constexpr bool is_specialization_v = false;

		template <template <class...> class Template, class... Types>
		constexpr bool is_specialization_v<Template<Types...>, Template> = true;

		template<typename T, template<typename...> typename Template>
		struct is_specialization : std::bool_constant<is_specialization_v<T, Template>> {};

		template<typename T>
		struct template_parameters {};

		template<template<typename...> typename T, typename... TArgs>
		struct template_parameters<T<TArgs...>>
		{
			using as_tuple = std::tuple<TArgs...>;

			template<size_t Index>
			using at = std::tuple_element_t<Index, as_tuple>;
		};

		template<typename T>
		using template_parameters_t = typename template_parameters<T>::as_tuple;

		template<typename T, size_t Index>
		using template_parameter_at = typename template_parameters<T>::template at<Index>;


		namespace Internal {

			template<typename T>
			struct return_type_function;

			template<typename Return, typename... Args>
			struct return_type_function<Return(*)(Args...)>
			{
				using type = Return;
			};

			template<typename Return, typename Object, typename... Args>
			struct return_type_function<Return(Object::*)(Args...)>
			{
				using type = Return;
			};

			template<typename Return, typename Object, typename... Args>
			struct return_type_function<Return(Object::*)(Args...) const>
			{
				using type = Return;
			};

		}

		template<typename T>
		using return_type_function = Internal::return_type_function<T>;

		template<typename T>
		using return_type_function_t = typename return_type_function<T>::type;

		template<typename T>
		using return_type_t = return_type_function_t<T>;

	}

	namespace Concepts {

		template<typename T>
		concept pointer = std::is_pointer_v<T>;

		using std::same_as;
		using std::convertible_to;
		using std::constructible_from;

		using std::derived_from;

		template<typename T0, typename T1>
		concept not_same_as = !same_as<T0, T1>;

		template<typename T, typename... Others>
		concept any_of = (same_as<T, Others> || ...);

		template<typename T, typename... Others>
		concept all_of = (same_as<T, Others> && ...);

	}

}
