/**
 * @file ParserValue.hpp
 * @brief Format-agnostic document tree produced by every reader (JSON, YAML, TOML, Command Line).
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>

#include <Parser/ParserError.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @enum EValueKind
     * @brief Dynamic type of an FParserValue.
     */
    enum class EValueKind : UInt8
    {
        Null,    /**< NullPtrType */
        Bool,    /**< Bool */
        Integer, /**< Int8 Int16 Int32 Int64 | UInt8 UInt16 UInt32 UInt64 */
        Float,   /**< Float32 Float64 */
        String,  /**< AnsiChar */
        Text,    /**< WideChar */
        Array,   /**< TArray */
        Object,  /**< Object */
        Opaque,  /**< IParserOpaque */
    };

    /**
     * @class IParserOpaque
     * @brief A live C++ entity carried by a document node: no format can express it, a TParserBinding reads it back.
     */
    class CORE_EXPORT IParserOpaque
    {
    public:

        virtual ~IParserOpaque () noexcept = default;

        /** @brief Identifies the dynamic type (FHash::TypeHash of what the implementation stands for). */
        [[nodiscard]] virtual UInt64 GetTypeToken () const noexcept = 0;

        /** @brief Human readable type name, used by writers and diagnostics. */
        [[nodiscard]] virtual FStringView GetTypeName () const noexcept = 0;
    };

    /* */

    /**
     * @struct FParserValue
     * @brief One node of a parsed document.
     */
    struct CORE_EXPORT FParserValue
    {
        static constexpr USize NoIndex = static_cast<USize>( -1 );

        EValueKind Kind  = EValueKind::Null;
        Bool bBoolean    = false;    /**< Kind == Bool */
        Bool bNegative   = false;    /**< Kind == Integer */
        UInt64 Magnitude = 0;        /**< Kind == Integer */
        Float64 Real     = 0.0;      /**< Kind == Float */
        FString Text;                /**< Kind == String | Text. Opaque: "<TypeName>", what writers emit. */
        TVector<FParserValue> Items; /**< Kind == Array: elements. Kind == Object: member values. */
        TVector<FString> Keys;       /**< Kind == Object: member keys. */
        FParserLocation Location;
        TSharedPtr<IParserOpaque> Opaque{}; /**< Kind == Opaque: shared by every copy of the node. */

    public:

        [[nodiscard]] static FParserValue MakeNull ( const FParserLocation InLocation = {} ) noexcept;

        [[nodiscard]] static FParserValue MakeBool ( const Bool bInValue, const FParserLocation InLocation = {} ) noexcept;

        [[nodiscard]] static FParserValue
        MakeInteger ( const UInt64 InMagnitude, const Bool bInNegative, const FParserLocation InLocation = {} ) noexcept;

        [[nodiscard]] static FParserValue MakeFloat ( const Float64 InValue, const FParserLocation InLocation = {} ) noexcept;

        [[nodiscard]] static FParserValue MakeString ( FString InText, const FParserLocation InLocation = {} ) noexcept;

        [[nodiscard]] static FParserValue MakeText ( FString InText, const FParserLocation InLocation = {} ) noexcept;

        [[nodiscard]] static FParserValue MakeArray ( const FParserLocation InLocation = {} ) noexcept;

        [[nodiscard]] static FParserValue MakeObject ( const FParserLocation InLocation = {} ) noexcept;

        /** @brief Wraps InOpaque; an empty pointer yields a Null node. */
        [[nodiscard]] static FParserValue MakeOpaque ( TSharedPtr<IParserOpaque> InOpaque ) noexcept;

    public:

        /** @brief Index of an object member by exact key, or NoIndex. */
        [[nodiscard]] USize IndexOf ( const FStringView InKey ) const noexcept;

        /** @brief Returns whether the object has a member with the given key. */
        [[nodiscard]] Bool HasKey ( const FStringView InKey ) const noexcept;

        /** @brief Returns a pointer to the object member with the given key, or nullptr if not found. */
        [[nodiscard]] const FParserValue *Find ( const FStringView InKey ) const noexcept;

        /** @brief Returns a pointer to the object member with the given key, or nullptr if not found. */
        [[nodiscard]] FParserValue *Find ( const FStringView InKey ) noexcept;

        /** @brief Appends an object member. */
        void Append ( FString InKey, FParserValue InValue );
    };

} // namespace Parser

} // namespace Lumen
