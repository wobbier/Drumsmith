using System.IO;
using Sharpmake;

[module: Sharpmake.Include("Engine/Engine.sharpmake.cs")]

[Generate]
public class SharpGameProject : BaseGameProject
{
    public SharpGameProject()
        : base()
    {
        Name = "Drumsmith";

        // Outside the unity blobs (see CompileOutsideUnityBlobs): file-local kPi, kModel, Hash,
        // Pulse, Axis, kX... that match a neighbour's, mostly in Venue/.
        CompileOutsideUnityBlobs(
            "Components/MainMenuController.cpp",
            "Components/PracticeMenuController.cpp",
            "CoreGame/Practice.cpp",
            "CoreGame/Progression.cpp",
            "Cores/NoteHighwayCore.cpp",
            "Editor/TrackEditor.cpp",
            "Venue/Band.cpp",
            "Venue/Crowd.cpp",
            "Venue/Director.cpp",
            "Venue/LyricBoard.cpp",
            "Venue/Performer.cpp",
            "Venue/Puppet.cpp",
            "Venue/StageSet.cpp",
            "Venue/VenuePlan.cpp",
            "Venue/VenueRegistry.cpp",
            "Venue/VenueScene.cpp",
            "Venue/VenueShow.cpp");
    }

    protected override bool UseUnityBuild => true;

    public override void ConfigureAll(Project.Configuration conf, CommonTarget target)
    {
        base.ConfigureAll(conf, target);
                
        conf.IncludePaths.Add(Path.Combine("[project.SharpmakeCsPath]", "ThirdParty/rtmidi"));
        conf.IncludePaths.Add(Path.Combine("[project.SharpmakeCsPath]", "ThirdParty/midifile/include"));
        conf.LibraryPaths.Add(Path.Combine("[project.SharpmakeCsPath]", $@"ThirdParty/Lib/{CommonTarget.GetThirdPartyOptimization(target.Optimization)}"));
        conf.IncludePaths.Add(Path.Combine("[project.SharpmakeCsPath]", "ThirdParty/USB-MIDI/include"));
        // The Track Editor builds on Havana's undo history and action routing (editor builds only;
        // the headers compile to nothing elsewhere).
        conf.IncludePaths.Add(Path.Combine("[project.SharpmakeCsPath]", "Engine/Modules/Havana/Source"));
    }


    public override void ConfigureWin64(Project.Configuration conf, CommonTarget target)
    {
        base.ConfigureWin64(conf, target);
        
        conf.LibraryFiles.Add("rtmidi");
        conf.LibraryFiles.Add("midifile");
        conf.LibraryFiles.Add("winmm.lib");
        conf.LibraryFiles.Add("winhttp.lib");
        //conf.Defines.Add("CPPHTTPLIB_OPENSSL_SUPPORT");

        {
            var copyDirBuildStep = new Configuration.BuildStepCopy(
                Path.Combine(Globals.RootDir, $@"ThirdParty/Bin/{CommonTarget.GetThirdPartyOptimization(target.Optimization)}/"),
                Globals.RootDir + "/.build/[target.Name]");

            copyDirBuildStep.IsFileCopy = false;
            copyDirBuildStep.CopyPattern = "*.dll";
            conf.EventPostBuildExe.Add(copyDirBuildStep);
        }
    }

    public override void ConfigureUWP(Configuration conf, CommonTarget target)
    {
        base.ConfigureUWP(conf, target);
        
        conf.LibraryFiles.Add("rtmidi");
        conf.LibraryFiles.Add("midifile");
        conf.LibraryFiles.Add("winmm.lib");
    }

    public override void ConfigureMac(Configuration conf, CommonTarget target)
    {
        base.ConfigureMac(conf, target);
        conf.IncludePaths.Add("/usr/local/include");
        conf.LibraryPaths.Add("/usr/local/lib");
        conf.LibraryPaths.Add(Path.Combine("[project.SharpmakeCsPath]", "ThirdParty/Lib/macOS/Release"));
        conf.LibraryFiles.Add("curl");
        conf.LibraryFiles.Add("midifile");
        conf.LibraryFiles.Add("rtmidi");
    }

    public override void ConfigureLinux(Configuration conf, CommonTarget target)
    {
        base.ConfigureLinux(conf, target);
        conf.LibraryPaths.Add(Path.Combine("[project.SharpmakeCsPath]", "ThirdParty/Lib/linux"));
        conf.LibraryFiles.Add("rtmidi");
        conf.LibraryFiles.Add("midifile");
        conf.LibraryFiles.Add( "libasound.so" );
        conf.LibraryFiles.Add( "libcurl.so" );
    }
}

[Generate]
public class SharpGameSolution : BaseGameSolution
{
    public SharpGameSolution()
        : base()
    {
        Name = "Drumsmith";

        Globals.FMOD_Win64_Dir = "C:/Program Files (x86)/FMOD SoundSystem/FMOD Studio API Windows/";
        Globals.FMOD_UWP_Dir = "C:/Program Files (x86)/FMOD SoundSystem/FMOD Studio API Universal Windows Platform/";
        Globals.FMOD_macOS_Dir = Util.GetCurrentSharpmakeFileInfo() + "/../ThirdParty/FMOD Programmers API/";
        //Globals.MONO_Win64_Dir = string.Empty;
        Globals.DOTNET_Win64_Dir = System.Environment.GetEnvironmentVariable("DOTNET_WIN64_NATIVE_DIR")
            ?? @"C:\Program Files\dotnet\packs\Microsoft.NETCore.App.Host.win-x64\8.0.29\runtimes\win-x64\native";
        Globals.IsPhysicsEnabled3D = true;
        //Globals.ExeName = "Drumsmith";
        System.Console.WriteLine(Globals.FMOD_macOS_Dir);
    }
}

[Generate]
public class UserGameScript : GameScript
{
    public UserGameScript() : base() { }

    public override void ConfigureAll(Configuration conf, CommonTarget target)
    {
        base.ConfigureAll(conf, target);
    }
}

[Generate]
public class UserSharpmakeProject : SharpmakeProjectBase
{
    public UserSharpmakeProject() : base() { }
}
