//
// Created by christopher.tubbs on 11/12/26.
//

#ifndef OWPLOG_CONCEPTS_H
#define OWPLOG_CONCEPTS_H
#include <memory>
#include <concepts>
#include <variant>

namespace owplog::concepts {
    template<typename C, typename C_PTR, typename CFG>
    concept SharedPointerFactory =
        std::is_class_v<C> &&
        std::is_class_v<CFG> &&
        std::same_as<C_PTR, std::shared_ptr<C>>;

    template<typename P, typename C, typename CFG>
    concept ConstructibleDerived =
        std::derived_from<C, P> &&
        std::constructible_from<C, const CFG&>;

    template<typename T>
    concept HasClassName = requires {
        {T::get_class_name()} -> std::convertible_to<const std::string&>;
    };

    template<typename T>
    concept ToStringable = requires(const T& object) {
        {object.to_string()} -> std::convertible_to<const std::string&>;
    };

    template<typename P, typename C>
    concept ChildHasClassName = std::derived_from<C, P> && HasClassName<C>;

    template<typename M, typename K>
    concept FindableMapping = requires(const M& mapping, const K& key) {
        typename M::mapped_type;
        typename M::const_iterator;

        { mapping.find(key) } -> std::same_as<typename M::const_iterator>;
        { mapping.end() } -> std::same_as<typename M::const_iterator>;
        { (mapping.find(key)->second) } -> std::convertible_to<const typename M::mapped_type&>;
    };

    template<typename T, typename V>
    struct is_variant_alternative : std::false_type {};

    template<typename T, typename... Ts>
    struct is_variant_alternative<T, std::variant<Ts...>>
        : std::bool_constant<(std::same_as<T, Ts> || ...)> {};
    /**
     * Restricts T to an alternative contained in variant V
     */
    template<typename T, typename V>
    concept VariantAlternative = is_variant_alternative<T, std::remove_cvref_t<V>>::value;

    template<typename T, typename V>
    concept VariantCompatible = VariantAlternative<std::remove_cvref_t<T>, V>;

    template<typename T>
    struct is_shared_ptr : std::false_type {};

    template<typename T>
    struct is_shared_ptr<std::shared_ptr<T>> : std::true_type {};

    template<typename T>
    concept SharedPointer = is_shared_ptr<std::remove_cvref_t<T>>::value;

    template<typename T>
    concept LoggerLike = requires(T& logger, const std::string_view message) {
        { logger.error(message) } -> std::same_as<void>;
        { logger.warning(message) } -> std::same_as<void>;
        { logger.info(message) } -> std::same_as<void>;
        { logger.debug(message) } -> std::same_as<void>;
    };
}
#endif //OWPLOG_CONCEPTS_H
