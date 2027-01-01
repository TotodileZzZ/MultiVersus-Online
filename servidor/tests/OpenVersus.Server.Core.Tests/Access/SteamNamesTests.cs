using OpenVersus.Server.Core.Access;
using Xunit;

namespace OpenVersus.Server.Core.Tests.Access;

public class SteamNamesTests
{
    [Fact]
    public void Reads_the_profiles_name() =>
        Assert.Equal("João <3", SteamNames.Parse("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><profile><steamID64>1</steamID64><steamID><![CDATA[João <3]]></steamID></profile>"));

    [Fact]
    public void An_error_answer_has_no_name() => Assert.Null(SteamNames.Parse("<response><error><![CDATA[none]]></error></response>"));

    [Theory]
    [InlineData("TotodileZ", "TotodileZ")]
    [InlineData("  a \t\n b\u200B\u0007 ", "a b")]
    [InlineData("abcdefghijklmnopqrstuvwxyz", "abcdefghijklmnopqrstuvwx")]
    [InlineData("abcdefghijklmnopqrstuvw😀", "abcdefghijklmnopqrstuvw")]
    [InlineData(" \u200B ", null)]
    [InlineData(null, null)]
    public void Cleans_the_name(string? name, string? expected) => Assert.Equal(expected, SteamNames.Clean(name));

    [Fact]
    public void Numbers_a_taken_name_within_the_limit()
    {
        Assert.Equal("Ana", SteamNames.Numbered("Ana", 1));
        Assert.Equal("Ana 2", SteamNames.Numbered("Ana", 2));
        Assert.Equal("abcdefghijklmnopqrstu 12", SteamNames.Numbered("abcdefghijklmnopqrstuvwx", 12));
    }
}
