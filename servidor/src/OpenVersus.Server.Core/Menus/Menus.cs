using System.ComponentModel;
using System.Text.Json.Nodes;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Options;

namespace OpenVersus.Server.Core.Menus;

// Turns off the menus a server where everyone owns everything has no use for: the battle pass and the store. Only
// answers change, nothing in the game, so it holds for every client (PC and console).
//
//   - Battle pass off: the calendar (get_hiss_calendar_events) has no battle pass event, which is what makes a track the
//     current pass, nor the missions' bonus event. The game has its own message for no active pass (UI
//     NoActiveBattlepassMessage). The home carousel, whose only card was the pass's, is off too.
//   - Store off: every store layout is answered as battlepass-variant always was, "no valid Layout models" (the game has a
//     widget for it, UMvsShopLoadErrorWidget), and the hiss feature toggles that put bundles on other screens are off.
//   - Max mastery: the account's and every fighter's level track is answered full, with every reward claimed
//     (RewardTracks.Maxed), and in the hiss its last tier does not recur: the level widget hides "to next level" only for
//     a track past its last tier that does not recur, else it counts to a tier that never ends.

/// <summary>Menus settings.</summary>
public sealed class MenuSettings
{
    [Description("The battle pass: its calendar event, the missions' bonus event and the home screen's carousel. Off: the game is told no pass is running.")]
    public bool BattlePass { get; set; } = true;

    [Description("The store's contents and the bundles shown on other screens. Off: every store layout is answered as not existing. Nothing can be bought on this server, and trying to closes the game.")]
    public bool Store { get; set; } = true;

    [Description("Account and fighter levels are full for everyone, every reward claimed, and the game shows no next level. Only while they are not each player's own (RewardTracks:CharacterMastery off).")]
    public bool MaxMastery { get; set; }

    [Description("The Gleamium every player is shown. With the store off there is nothing to spend it on.")]
    public int Gleamium { get; set; } = 9001;
}

/// <summary>What <see cref="MenuSettings"/> changes in the answers.</summary>
public static class MenuRules
{
    /// <summary>The layout whose answer, a "no valid Layout models" error, every store layout gets with the store off.</summary>
    public const string NoLayout = "battlepass-variant";

    // Between the config CRC's own small steps and the other offsets (multiples of 25,000: Testing Grounds, Arenas), so a
    // changed menu is never read from a cached hiss and the Crc stays within 32 bits.
    private const double BattlePassCrc = 5_000, StoreCrc = 10_000, MaxMasteryCrc = 2_500;

    private static readonly string[] s_passEvents = ["evt_battlepass_", "evt_bonus_mission_"];
    private static readonly string[] s_passToggles = ["IsBattlepassTiersSkipsEnabled", "Carousel"];
    private static readonly string[] s_storeToggles = ["EnableFeaturedBundlesInVariantSelect", "IsFeaturedBundlesInCarouselEnabled"];

    /// <summary>The settings (their defaults when the service has none).</summary>
    public static MenuSettings Of(IServiceProvider services) =>
        services.GetService<IOptionsMonitor<MenuSettings>>()?.CurrentValue ?? new MenuSettings();

    /// <summary>Added to the Crc, one value for each combination that is not the default.</summary>
    public static double CrcOffset(MenuSettings settings) => (settings.BattlePass ? 0 : BattlePassCrc) + (settings.Store ? 0 : StoreCrc)
        + (settings.MaxMastery ? MaxMasteryCrc : 0);

    /// <summary>Turns off in the hiss the feature toggles of what is off, and ends the level tracks with max mastery.</summary>
    public static void ApplyTo(JsonNode hiss, MenuSettings settings)
    {
        if (settings.MaxMastery && hiss["body"]?["Data"]?["milestone-reward-tracks"]?["_hydra_compressed"] is JsonObject tracks)
        {
            foreach (var (slug, entry) in tracks)
            {
                if (RewardTracks.RewardTrackSettings.IsMastery(slug) && entry?["data"] is JsonObject data)
                {
                    data["bDoesLastTierRecurInfinitely"] = false;
                }
            }
        }

        if (hiss["body"]?["Data"]?["feature-toggles"]?["_hydra_compressed"] is not JsonObject toggles)
        {
            return;
        }

        foreach (string toggle in (settings.BattlePass ? [] : s_passToggles).Concat(settings.Store ? [] : s_storeToggles))
        {
            toggles[toggle] = false;
        }
    }

    /// <summary>Takes the battle pass's events out of the event calendar; true when it changed.</summary>
    public static bool AdjustEvents(JsonNode calendar, MenuSettings settings) =>
        !settings.BattlePass && Remove(calendar, e => s_passEvents.Any(p => Text(e["name"]).StartsWith(p, StringComparison.Ordinal)));

    private static bool Remove(JsonNode calendar, Func<JsonObject, bool> match)
    {
        if (calendar["body"]?["Events"] is not JsonArray events)
        {
            return false;
        }

        var gone = events.OfType<JsonObject>().Where(match).ToList();
        gone.ForEach(e => events.Remove(e));
        return gone.Count > 0;
    }

    private static string Text(JsonNode? node) => node is JsonValue v && v.TryGetValue(out string? text) ? text : "";
}
