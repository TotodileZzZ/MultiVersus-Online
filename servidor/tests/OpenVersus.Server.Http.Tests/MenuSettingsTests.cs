using System.Net;
using System.Text.Json.Nodes;
using Microsoft.AspNetCore.Hosting;
using OpenVersus.Server.Core.Menus;
using OpenVersus.Server.Core.Static;
using OpenVersus.Server.Http.Shared.Hosting;
using HydraCodec = OpenVersus.Server.Core.Hydra.Hydra;

namespace OpenVersus.Server.Http.Tests;

/// <summary>Menus:BattlePass and Menus:Store off: no battle pass event, no store layout, and a Crc of their own.</summary>
public sealed class MenuSettingsTests(GameAppFactory factory) : IClassFixture<GameAppFactory>
{
    private async Task<JsonNode> GetAsync(string path, bool on)
    {
        using var app = factory.WithWebHostBuilder(b => b.UseSetting("Menus:BattlePass", on.ToString()).UseSetting("Menus:Store", on.ToString()));
        var client = app.CreateClient();
        client.DefaultRequestHeaders.Add(HydraToken.Header, GameAppFactory.Token());
        using var response = await client.GetAsync(path);
        Assert.Equal(HttpStatusCode.OK, response.StatusCode);
        byte[] body = await response.Content.ReadAsByteArrayAsync();
        return JsonNode.Parse(response.Content.Headers.ContentType?.MediaType == HydraBodies.ContentType ? HydraCodec.DecodeToJson(body) : System.Text.Encoding.UTF8.GetString(body))!;
    }

    private static List<string> Names(JsonNode calendar) => [.. calendar["body"]!["Events"]!.AsArray().Select(e => e!["name"]!.GetValue<string>())];

    [Fact]
    public async Task OffTheCalendarHasNoBattlePassAndKeepsTheRest()
    {
        var on = Names(await GetAsync("/ssc/invoke/get_hiss_calendar_events", on: true));
        var off = Names(await GetAsync("/ssc/invoke/get_hiss_calendar_events", on: false));
        Assert.Equal(["evt_battlepass_season_five", "evt_bonus_mission_s5"], on.Except(off));
        Assert.Contains("event_rankedseason5", off);
    }

    [Theory]
    [InlineData("main-variant")]
    [InlineData("skin-variant")]
    [InlineData("currency-variant")]
    public async Task OffEveryStoreLayoutIsTheNoLayoutAnswer(string variant)
    {
        string path = $"/layout/dokken-layout-type/personalized/{variant}/x";
        Assert.Equal(variant, (await GetAsync(path, on: true))["variant_slug"]!.GetValue<string>());
        Assert.True(JsonNode.DeepEquals(JsonNode.Parse(StaticResponses.Json("layout-battlepass-variant")), await GetAsync(path, on: false)));
    }

    [Fact]
    public async Task MaxMasteryFillsEveryLevelTrackAndEndsIt()
    {
        using var app = factory.WithWebHostBuilder(b => b.UseSetting("Menus:MaxMastery", "true"));
        var client = app.CreateClient();
        client.DefaultRequestHeaders.Add(HydraToken.Header, GameAppFactory.Token());
        using var response = await client.GetAsync("/ssc/invoke/get_milestone_reward_tracks");
        byte[] body = await response.Content.ReadAsByteArrayAsync();
        var answer = JsonNode.Parse(response.Content.Headers.ContentType?.MediaType == HydraBodies.ContentType ? HydraCodec.DecodeToJson(body) : System.Text.Encoding.UTF8.GetString(body))!;
        using var template = typeof(MenuRules).Assembly.GetManifestResourceStream("OpenVersus.Server.Core.Hiss.hiss-amalgamation.json")!;
        var hiss = JsonNode.Parse(template)!;
        MenuRules.ApplyTo(hiss, new MenuSettings { MaxMastery = true });
        var tracks = hiss["body"]!["Data"]!["milestone-reward-tracks"]!["_hydra_compressed"]!.AsObject();
        int full = 0;
        foreach (var state in answer["body"]!["RewardTrackStates"]!.AsArray())
        {
            string slug = state!["TrackSlug"]!.GetValue<string>();
            if (!slug.StartsWith("mrt_mastery_", StringComparison.OrdinalIgnoreCase) || tracks[slug]?["data"] is not JsonObject data || data["Tiers"] is not JsonArray { Count: > 0 } tiers)
            {
                continue;
            }

            full++;
            Assert.False(data["bDoesLastTierRecurInfinitely"]!.GetValue<bool>());
            Assert.Equal(tiers.Max(t => t!["ScoreThreshold"]!.GetValue<double>()), state["CurrentScore"]!.GetValue<double>());
            Assert.True(state["CurrentTier"]!.GetValue<int>() >= tiers.Count);
            Assert.Equal(tiers.Count, state["CompletedTiers"]!.AsArray().Count);
            var claimed = state["ClaimedRewards"]!.AsArray().Select(r => r!.GetValue<string>()).ToHashSet();
            Assert.All(tiers.SelectMany(t => t!["Rewards"]!.AsArray()), r => Assert.Contains(r!["RewardGuid"]!.GetValue<string>(), claimed));
            int from = state["InfiniteTierThreshold"]!.GetValue<int>();
            Assert.True(from < 0 || state["HighestClaimedInifiniteTier"]!.GetValue<int>() >= state["CurrentTier"]!.GetValue<int>());
            Assert.All(data["RewardsForEveryTier"] as JsonArray ?? [], r => Assert.Contains(r!["RewardGuid"]!.GetValue<string>(), claimed));
        }

        Assert.Equal(37, full);
    }

    // A completed tier with a reward left to claim lights the "!" of its menu tab, and with the pass off nothing there
    // can put it out.
    [Theory]
    [InlineData("true", "mrt_battlepass_season_five")]
    [InlineData("false", "")]
    public async Task WithThePassOffNoTrackHasARewardToClaim(string pass, string expected)
    {
        using var app = factory.WithWebHostBuilder(b => b.UseSetting("Menus:MaxMastery", "true").UseSetting("Menus:BattlePass", pass));
        var client = app.CreateClient();
        client.DefaultRequestHeaders.Add(HydraToken.Header, GameAppFactory.Token());
        using var response = await client.GetAsync("/ssc/invoke/get_milestone_reward_tracks");
        byte[] body = await response.Content.ReadAsByteArrayAsync();
        var answer = JsonNode.Parse(response.Content.Headers.ContentType?.MediaType == HydraBodies.ContentType ? HydraCodec.DecodeToJson(body) : System.Text.Encoding.UTF8.GetString(body))!;
        using var template = typeof(MenuRules).Assembly.GetManifestResourceStream("OpenVersus.Server.Core.Hiss.hiss-amalgamation.json")!;
        var tracks = JsonNode.Parse(template)!["body"]!["Data"]!["milestone-reward-tracks"]!["_hydra_compressed"]!.AsObject();
        var waiting = new List<string>();
        foreach (var state in answer["body"]!["RewardTrackStates"]!.AsArray())
        {
            string slug = state!["TrackSlug"]!.GetValue<string>();
            var completed = state["CompletedTiers"]!.AsArray().Select(t => t!.GetValue<string>()).ToHashSet();
            var claimed = state["ClaimedRewards"]!.AsArray().Select(r => r!.GetValue<string>()).ToHashSet();
            // The game goes by the level: on a track the data does not have, none of its rewards can be listed as claimed.
            Assert.True(tracks[slug] is not null || state["CurrentTier"]!.GetValue<int>() == 0, slug);
            if ((tracks[slug]?["data"]?["Tiers"] as JsonArray ?? []).Any(t => completed.Contains(t!["TierGuid"]!.GetValue<string>())
                && t["Rewards"]!.AsArray().Any(r => !claimed.Contains(r!["RewardGuid"]!.GetValue<string>()))))
            {
                waiting.Add(slug);
            }
        }

        Assert.Equal(expected, string.Join(",", waiting));
    }

    [Fact]
    public void TheTogglesAndTheCrcFollowTheSettings()
    {
        var hiss = JsonNode.Parse("""{"body":{"Data":{"feature-toggles":{"_hydra_compressed":{"Arena":true,"Carousel":true,"IsBattlepassTiersSkipsEnabled":true,"EnableFeaturedBundlesInVariantSelect":true,"IsFeaturedBundlesInCarouselEnabled":true}}}}}""")!;
        MenuRules.ApplyTo(hiss, new MenuSettings());
        var toggles = hiss["body"]!["Data"]!["feature-toggles"]!["_hydra_compressed"]!.AsObject();
        Assert.All(toggles, t => Assert.True(t.Value!.GetValue<bool>()));
        MenuRules.ApplyTo(hiss, new MenuSettings { BattlePass = false, Store = false });
        Assert.Equal(["Arena"], toggles.Where(t => t.Value!.GetValue<bool>()).Select(t => t.Key));
        Assert.Equal(0, MenuRules.CrcOffset(new MenuSettings()));
        Assert.Equal(8, new[] { 0, 5_000, 10_000, 15_000 }.SelectMany(o => new[] { o, o + MenuRules.CrcOffset(new MenuSettings { MaxMastery = true }) }).Distinct().Count());
        Assert.Equal(4, new[] { (true, true), (true, false), (false, true), (false, false) }.Select(c => MenuRules.CrcOffset(new MenuSettings { BattlePass = c.Item1, Store = c.Item2 })).Distinct().Count());
    }
}
