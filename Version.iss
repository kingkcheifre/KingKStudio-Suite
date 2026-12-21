#define ChannelHandle FileOpen("Updates\Crown.channel")
#define ChannelLine FileRead(ChannelHandle)
#expr FileClose(ChannelHandle)
#define SuiteVersion Copy(ChannelLine, Pos("|",ChannelLine)+1, Len(ChannelLine))
#if ChannelLine != "KingKStudio.Crown|" + SuiteVersion || GetVersionNumbersString(DawFile) != SuiteVersion + ".0" || GetVersionNumbersString(HelperFile) != SuiteVersion + ".0"
#error Release blocked: Crown.channel, DAW and update helper versions must match.
#endif
