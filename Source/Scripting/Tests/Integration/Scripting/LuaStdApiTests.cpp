/**
 * @file LuaStdApiTests.cpp
 * @brief Hand-written LSP namespace files in Scripts/Std match the live scriptable bus topics and fields.
 */

#include <Filesystem/File.hpp>
#include <Filesystem/IFileSystem.hpp>

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>

#include <ScriptingModule.hpp>

#include <Services/InputService.hpp>

#include <Scripting/ScriptApi.hpp>

#include <Algo/Sort.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Map.hpp>
#include <Tests/UnitTest.hpp>

#include "../../Functional/Scripting/ScriptingTestModules.hpp"

namespace Lumen
{

namespace
{

    struct FNamespaceDoc
    {
        TVector<FString> Members;
        TMap<FString, FString> ParamType;
    };

    [[nodiscard]] FString FirstWord ( const FString &InText ) noexcept
    {
        const USize Space = InText.find( ' ' );
        return InText.substr( 0U, Space == FString::npos ? InText.size() : Space );
    }

    [[nodiscard]] FString ParamTypeOf ( const FString &InLine ) noexcept
    {
        const USize FunPos = InLine.find( "fun(Payload: " );
        if ( FunPos != FString::npos )
        {
            const USize Begin = FunPos + 13U;
            return InLine.substr( Begin, InLine.find( ')', Begin ) - Begin );
        }

        const USize Hash       = InLine.find( '#' );
        const FString Clean    = InLine.substr( 0U, Hash );
        const USize FirstSpace = Clean.find( ' ' );
        const USize TypeSpace  = FirstSpace == FString::npos ? FString::npos : Clean.find( ' ', FirstSpace + 1U );
        FString Type           = Clean.substr( TypeSpace + 1U );
        while ( not Type.empty() and ( Type.back() == ' ' or Type.back() == '?' ) )
        {
            Type.pop_back();
        }
        return Type;
    }

    /**
     * @brief Collects `---@class` field lists across all files and namespace members from one namespace file. A class
     *        written `Name : Base` also has the fields of Base, declared before it.
     */
    void ParseClassBlock ( const FString &InLine, FString &InOutClass, TMap<FString, TVector<FString>> &OutClasses ) noexcept
    {
        if ( InLine.starts_with( "---@class " ) )
        {
            InOutClass = FirstWord( InLine.substr( 10U ) );
            TVector<FString> Inherited;
            if ( const USize Separator = InLine.find( " : " ); Separator != FString::npos )
            {
                const auto Base = OutClasses.find( FirstWord( InLine.substr( Separator + 3ULL ) ) );
                if ( Base != OutClasses.end() )
                {
                    Inherited = Base->second;
                }
            }
            OutClasses.try_emplace( InOutClass, std::move( Inherited ) );
        }
        else if ( not InOutClass.empty() and InLine.starts_with( "---@field " ) )
        {
            FString Field = FirstWord( InLine.substr( 10U ) );
            if ( not Field.empty() and Field.back() == '?' )
            {
                Field.pop_back();
            }
            OutClasses[InOutClass].push_back( std::move( Field ) );
        }
        else
        {
            InOutClass.clear();
        }
    }

    void CollectLines ( const FString &InText, const TFunction<void( const FString & )> &InCallback ) noexcept
    {
        USize Position = 0ULL;
        while ( Position <= InText.size() )
        {
            const USize Newline = InText.find( '\n', Position );
            FString Line        = InText.substr( Position, Newline == FString::npos ? FString::npos : Newline - Position );
            if ( not Line.empty() and Line.back() == '\r' )
            {
                Line.pop_back();
            }
            InCallback( Line );
            if ( Newline == FString::npos )
            {
                break;
            }
            Position = Newline + 1ULL;
        }
    }

    [[nodiscard]] TVector<FString> LiveFieldNames ( const Script::FValue &InFields ) noexcept
    {
        TVector<FString> Names = InFields.Keys;
        Algo::Sort( Names, [] ( const FString &A, const FString &B ) noexcept
        {
            return A < B;
        } );
        return Names;
    }

    void CheckNamespaceDoc ( const FString &InNamespace,
                             const FString &InText,
                             const Scripting::FScriptApi &InApi,
                             const TMap<FString, TVector<FString>> &InClasses,
                             TVector<FString> &OutFailures ) noexcept
    {
        FNamespaceDoc Doc;
        FString LastParamLine;
        CollectLines( InText, [&] ( const FString &Line ) noexcept
        {
            if ( Line.starts_with( "---@param " ) )
            {
                LastParamLine = Line;
                return;
            }
            if ( Line.starts_with( "function Ns." ) )
            {
                constexpr USize PrefixLength = 12U; /**< strlen("function Ns.") */
                const USize LParam           = Line.find( "(", PrefixLength );
                const USize Colon            = Line.find( ":Subscribe", PrefixLength );
                const Bool bEvent            = Colon != FString::npos;
                const USize EndPos           = bEvent ? Colon : LParam;
                const FString Member         = Line.substr( PrefixLength, EndPos - PrefixLength );
                Doc.Members.push_back( Member );
                Doc.ParamType[Member] = ParamTypeOf( LastParamLine );
                LastParamLine.clear();
                return;
            }
            if ( Line.empty() or Line.starts_with( "---@class " ) )
            {
                LastParamLine.clear();
            }
        } );

        Algo::Sort( Doc.Members, [] ( const FString &A, const FString &B ) noexcept
        {
            return A < B;
        } );
        const TVector<Scripting::FScriptApiEntry> LiveEntries = InApi.List( InNamespace );
        TVector<FString> LiveMembers;
        for ( const Scripting::FScriptApiEntry &Entry : LiveEntries )
        {
            LiveMembers.push_back( Entry.Member );
        }

        if ( Doc.Members != LiveMembers )
        {
            OutFailures.push_back( "Lumen." + InNamespace + " topics mismatch.\n  declared: " + JoinStrings( Doc.Members, ", " ) +
                                   "\n  live:     " + JoinStrings( LiveMembers, ", " ) );
        }

        for ( const Scripting::FScriptApiEntry &Entry : LiveEntries )
        {
            const auto It = Doc.ParamType.find( Entry.Member );
            if ( It == Doc.ParamType.end() )
            {
                continue;
            }
            const auto Schema = InApi.Describe( Entry.QualifiedName );
            if ( not Schema )
            {
                OutFailures.push_back( "Cannot describe " + Entry.QualifiedName + ": " + Schema.Error().Message );
                continue;
            }
            const Script::FValue *const Fields = Schema->Find( "Fields" );
            if ( Fields == nullptr )
            {
                continue;
            }

            const FString &ClassName = It->second;
            const auto ClassIt       = InClasses.find( ClassName );
            if ( ClassIt == InClasses.end() )
            {
                OutFailures.push_back( Entry.QualifiedName + " payload type " + ClassName + " has no ---@class block." );
                continue;
            }
            TVector<FString> DeclaredFields = ClassIt->second;
            Algo::Sort( DeclaredFields, [] ( const FString &A, const FString &B ) noexcept
            {
                return A < B;
            } );
            const TVector<FString> LiveFields = LiveFieldNames( *Fields );
            if ( DeclaredFields != LiveFields )
            {
                OutFailures.push_back( Entry.QualifiedName + " fields (" + ClassName + ") mismatch.\n  declared: " +
                                       JoinStrings( DeclaredFields, ", " ) + "\n  live:     " + JoinStrings( LiveFields, ", " ) );
            }
        }
    }

    struct FReport final
    {
        TVector<FString> Failures;
    };

    class FStdCheckModule final : public Runtime::FEngineModule
    {
    public:

        FStdCheckModule ( Runtime::FEngineBus &InBus, FString InStdDir, FReport &InReport ) noexcept
            : FEngineModule( InBus, "StdCheck" ), StdDir( std::move( InStdDir ) ), Report( InReport )
        {
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            /** Headless has no window to advertise device events; real windowed sessions do. */
            Advertise( Topics::Input::KeyDown );
            Advertise( Topics::Input::KeyUp );
            Advertise( Topics::Input::Text );
            Advertise( Topics::Input::MouseDown );
            Advertise( Topics::Input::MouseUp );
            Advertise( Topics::Input::MouseDoubleClick );
            Advertise( Topics::Input::MouseMove );
            Advertise( Topics::Input::MouseWheel );
            Advertise( Topics::Input::FocusChanged );
            Subscribe( Topics::Frame::Update, this, &FStdCheckModule::OnUpdate );
            return {};
        }

    private:

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            if ( bDone )
            {
                return;
            }
            bDone = true;

            const Scripting::FScriptApi Api( *Bus, "Console", Scripting::FScriptPermissions::AllowEverything() );
            Filesystem::IFileSystem &Disk = Filesystem::GetDefaultFileSystem();
            TVector<Filesystem::FPath> LuaFiles;

            Disk.ForEachEntry( Filesystem::FPath( StdDir ), false, [&] ( const Filesystem::FPath &InEntry, const Bool ) -> Bool
            {
                if ( InEntry.GetFilename().size() > 4U and
                     InEntry.GetFilename().substr( InEntry.GetFilename().size() - 4U ) == ".lua" )
                {
                    LuaFiles.push_back( InEntry );
                }
                return true;
            } );

            TMap<FString, TVector<FString>> Classes;
            for ( const Filesystem::FPath &File : LuaFiles )
            {
                const auto Text = Filesystem::FFile::ReadAllText( Disk, File );
                if ( not Text )
                {
                    Report.Failures.push_back( "Cannot read " + File.ToString() );
                    continue;
                }
                FString CurrentClass;
                CollectLines( *Text, [&] ( const FString &Line ) noexcept
                {
                    ParseClassBlock( Line, CurrentClass, Classes );
                } );
            }

            for ( const Filesystem::FPath &File : LuaFiles )
            {
                const FString Filename( File.GetFilename() );
                if ( Filename == "_Lumen.lua" or Filename == "Maths.lua" )
                {
                    continue;
                }
                const auto Text = Filesystem::FFile::ReadAllText( Disk, File );
                if ( not Text )
                {
                    Report.Failures.push_back( "Cannot read " + File.ToString() );
                    continue;
                }
                const FString Namespace = Filename.substr( 0U, Filename.size() - 4U );
                CheckNamespaceDoc( Namespace, *Text, Api, Classes, Report.Failures );
            }

            Send( Topics::Engine::ExitRequested, Runtime::FBusExitRequested{} );
        }

        FString StdDir;
        FReport &Report;
        Bool bDone = false;
    };

} // namespace

LUMEN_INTEGRATION_TEST( LuaStdApi, LspNamespaceFilesMatchLiveBusTopicsAndPayloadFields )
{
    const Tests::FPluginScope Plugins;

    Runtime::FEngineConfig Config;
    Config.RuntimeConfig.bHeadless      = true;
    Config.RuntimeConfig.MaxFrames      = 8ULL;
    Config.RenderingConfig.MaxFrameRate = 0U;

    FReport Report;
    {
        Runtime::FEngineRuntime Engine{ Config };
        Runtime::FEngineBus &Bus = Engine.GetBus();
        LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<Scripting::FScriptingModule>( Bus, Config ) ) );
        const auto StdDir = Filesystem::GetExecutableDirectory();
        LUMEN_CHECK_HAS_VALUE( StdDir );
        LUMEN_CHECK_HAS_VALUE(
            Engine.AddModule( MakeUnique<FStdCheckModule>( Bus, ( *StdDir / "Lumen/Scripts/Std" ).ToString(), Report ) ) );
        const auto Ran = Engine.Run();
        LUMEN_CHECK_MSG( Ran.HasValue(), Ran ? "" : Ran.Error().Message.c_str() );
    }

    LUMEN_CHECK_MSG( Report.Failures.empty(), JoinStrings( Report.Failures, "\n\n" ).c_str() );
}

} // namespace Lumen
