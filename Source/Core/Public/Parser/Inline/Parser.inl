/**
 * @file Parser.inl
 * @brief Inline facade implementation.
 */

#pragma once

#include <Filesystem/File.hpp>

#include <Concepts/SameAs.hpp>

#include <Meta/Reflection.hpp>

#include <Parser/Parser.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Internal
 */

namespace Lumen
{

namespace Parser
{

    namespace Internal
    {

        /** @brief Stamps InSource on the error of a failed result; passes a success through unchanged. */
        template <typename TObject>
        TParseResult<TObject> WithSource /**< NOLINT(misc-use-internal-linkage) */
            ( TParseResult<TObject> InResult, FString InSource )
        {
            if ( InResult )
            {
                return InResult;
            }
            FParserError Error = std::move( InResult ).Error();
            Error.Source       = std::move( InSource );
            return MakeUnexpected<FParserError>( std::move( Error ) );
        }

        /* */

        /** @brief Shared body of FromJSON / FromTOML / FromYAML: read a DOM, then bind it. */
        template <typename TTarget, typename TReader>
        TParseResult<void> ParseAndBind /**< NOLINT(misc-use-internal-linkage) */
            ( const FStringView InText, TTarget &OutTarget, const FDeserializeOptions &InOptions, TReader &InReader )
        {
            LUMEN_EXPECT( Node, InReader( InText ) );
            return Deserialize( Node, OutTarget, InOptions );
        }

        /* */

        template <typename TValue>
        void
        AppendHelp ( FString &Out, const TValue &InValue, const FStringView InPath, const FStringView InPrefix ) /** NOLINT */
        {
            using Bare = std::remove_cvref_t<TValue>;
            if constexpr ( Concepts::CSameAs<Bare, FParserValue> )
            {
                /** NOTE: An untyped subtree: its schema belongs to whoever reads it. */
                Out += std::format( "  {}{}.<Name>.<Field> <value>\n", InPrefix, InPath );
            }
            else if constexpr ( Meta::CReflected<Bare> and not CParserBound<Bare> )
            {
                Meta::ForEachMember( InValue, [&] ( const FStringView Name, const auto &Field )
                {
                    AppendHelp( Out, Field, JoinPath( InPath, Name ), InPrefix );
                } );
            }
            else
            {
                Out += std::format( "  {}{} <{}>  (default: ", InPrefix, InPath, Meta::TypeName<Bare>() );
                Out += WriteJSON( Serialize( InValue ), FJSONOptions{ .bPretty = false } );
                Out += ")\n";
            }
        }

    } // namespace Internal

    /**
     * Public
     */

    template <typename TTarget>
    TParseResult<void> FromJSON ( const FStringView InText, TTarget &OutTarget, const FDeserializeOptions &InOptions )
    {
        return Internal::ParseAndBind( InText, OutTarget, InOptions, ReadJSON );
    }

    /* */

    template <typename TTarget>
    TParseResult<void> FromTOML ( const FStringView InText, TTarget &OutTarget, const FDeserializeOptions &InOptions )
    {
        return Internal::ParseAndBind( InText, OutTarget, InOptions, ReadTOML );
    }

    /* */

    template <typename TTarget>
    TParseResult<void> FromYAML ( const FStringView InText, TTarget &OutTarget, const FDeserializeOptions &InOptions )
    {
        return Internal::ParseAndBind( InText, OutTarget, InOptions, ReadYAML );
    }

    /* */

    template <typename TTarget>
    TParseResult<void>
    FromCommandLine ( const Int32 Argc, const AnsiChar *Argv[], TTarget &OutTarget, const FDeserializeOptions &InOptions )
    {
        FDeserializeOptions Options = InOptions;
        Options.bCoerceStrings      = true;

        /**
         * INFO: Read the CLI, Assert and then try to Deserialize.
         */

        LUMEN_EXPECT( Node, ReadCommandLine( Argc, Argv ) );
        return Internal::WithSource( Deserialize( Node, OutTarget, Options ), "<Command Line>" );
    }

    /* */

    template <typename TTarget>
    TParseResult<void> FromFile ( const Filesystem::FPath &InPath, TTarget &OutTarget, const FDeserializeOptions &InOptions )
    {
        return FromFile( Filesystem::GetDefaultFileSystem(), InPath, OutTarget, InOptions );
    }

    /* */

    template <typename TTarget>
    TParseResult<void> FromFile ( Filesystem::IFileSystem &InFileSystem,
                                  const Filesystem::FPath &InPath,
                                  TTarget &OutTarget,
                                  const FDeserializeOptions &InOptions )
    {
        TExpected<FString, Filesystem::EFileError> Text = Filesystem::FFile::ReadAllText( InFileSystem, InPath );
        if ( not Text )
        {
            return MakeIoFailure( std::format( "cannot read '{}': {}", InPath.ToString(), Meta::EnumName( Text.Error() ) ) );
        }

        /**
         * INFO: Parse the file based on its extension.
         */

        const FStringView Extension = InPath.GetExtension();
        TParseResult<void> Result   = ParseFailure(
            EParseErrorCode::UnsupportedFormat,
            std::format( "unsupported configuration extension '{}' (expected .json, .toml, .yaml or .yml)", Extension ) );

        if ( EqualsIgnoreCase( Extension, "json" ) )
        {
            Result = FromJSON( *Text, OutTarget, InOptions );
        }
        else if ( EqualsIgnoreCase( Extension, "toml" ) )
        {
            Result = FromTOML( *Text, OutTarget, InOptions );
        }
        else if ( EqualsIgnoreCase( Extension, "yaml" ) or EqualsIgnoreCase( Extension, "yml" ) )
        {
            Result = FromYAML( *Text, OutTarget, InOptions );
        }

        return Internal::WithSource( std::move( Result ), InPath.ToString() );
    }

    /* */

    template <typename TObject> FString BuildCommandLineHelp ( const TObject &InDefaults, const FStringView InOptionPrefix )
    {
        FString Out;
        Internal::AppendHelp( Out, InDefaults, {}, InOptionPrefix );
        return Out;
    }

} // namespace Parser

} // namespace Lumen
