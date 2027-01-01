using System.ComponentModel;
using System.Text;
using System.Text.RegularExpressions;
using System.Xml;
using System.Xml.Linq;
using Microsoft.Extensions.Logging;
using MongoDB.Bson;
using MongoDB.Driver;
using OpenVersus.Server.Core.Bans;

namespace OpenVersus.Server.Core.Access;

/// <summary>Naming players after their Steam profile.</summary>
public sealed class SteamNameSettings
{
    [Description("Gives an account that still has its generated name (OpenVersus_ and digits) its Steam profile's name at login, when its Steam id was proved. Asks steamcommunity.com for the public profile.")]
    public bool Enabled { get; set; }
}

/// <summary>
/// A player's public Steam name, made into a name this server takes: no control characters, at most 24 characters, no
/// listed term, not another player's (a number is added). Any failure gives null: the login goes on with the name it has.
/// </summary>
internal static class SteamNames
{
    public const string HttpClient = "steam-profiles";
    public const int MaxLength = 24;
    private const int MaxProfileBytes = 512 * 1024;

    public static async Task<string?> FindAsync(HttpClient http, string steamId, ObjectId player, IMongoCollection<BsonDocument> players, INameRules rules, ILogger log, CancellationToken ct)
    {
        if (steamId.Length != 17 || !steamId.All(char.IsAsciiDigit))
        {
            return null;
        }

        try
        {
            http.MaxResponseContentBufferSize = MaxProfileBytes;
            return await FreeAsync(Parse(await http.GetStringAsync($"https://steamcommunity.com/profiles/{steamId}?xml=1", ct)), player, players, rules, log, ct);
        }
        catch (Exception e) when (e is HttpRequestException or XmlException || (e is OperationCanceledException && !ct.IsCancellationRequested))
        {
            log.LogWarning("The Steam name of player {Player} could not be read ({Error}); tried again at the next login", player, e.Message);
            return null;
        }
    }

    /// <summary><paramref name="wanted"/> cleaned and, when another player has it, numbered; null when it cannot be used.</summary>
    public static async Task<string?> FreeAsync(string? wanted, ObjectId player, IMongoCollection<BsonDocument> players, INameRules rules, ILogger log, CancellationToken ct)
    {
        try
        {
            string? name = Clean(wanted);
            if (name is null)
            {
                return null;
            }

            if (rules.Check(name).Hit is not null)
            {
                log.LogInformation("The Steam or console name of player {Player} contains a listed term: not used", player);
                return null;
            }

            for (int n = 1; n <= 99; n++)
            {
                string candidate = Numbered(name, n);
                var taken = Builders<BsonDocument>.Filter.Regex("name", new BsonRegularExpression($"^{Regex.Escape(candidate)}$", "i"))
                    & Builders<BsonDocument>.Filter.Ne("_id", player);
                if (await players.CountDocumentsAsync(taken, new CountOptions { Limit = 1 }, ct) == 0)
                {
                    return candidate;
                }
            }
        }
        catch (MongoException e)
        {
            log.LogWarning("The Steam or console name of player {Player} could not be read ({Error}); tried again at the next login", player, e.Message);
        }

        return null;
    }

    /// <summary>The steamID element of a profile's XML; null when there is none (an error answer).</summary>
    public static string? Parse(string xml)
    {
        using var reader = XmlReader.Create(new StringReader(xml), new XmlReaderSettings { DtdProcessing = DtdProcessing.Prohibit, XmlResolver = null });
        return XDocument.Load(reader).Root?.Element("steamID")?.Value;
    }

    /// <summary>The name without control, format and broken characters, its spaces collapsed, cut to <see cref="MaxLength"/>; null when nothing is left.</summary>
    public static string? Clean(string? name)
    {
        var text = new StringBuilder();
        foreach (var rune in (name ?? "").EnumerateRunes())
        {
            if (Rune.IsWhiteSpace(rune))
            {
                if (text.Length > 0 && text[^1] != ' ')
                {
                    text.Append(' ');
                }
            }
            else if (rune != Rune.ReplacementChar && !Rune.IsControl(rune) && Rune.GetUnicodeCategory(rune) != System.Globalization.UnicodeCategory.Format)
            {
                text.Append(rune.ToString());
            }
        }

        string clean = Cut(text.ToString(), MaxLength);
        return clean.Length > 0 ? clean : null;
    }

    /// <summary>The name for the first player who has it, then "name 2", "name 3"..., still within <see cref="MaxLength"/>.</summary>
    public static string Numbered(string name, int n) => n <= 1 ? name : $"{Cut(name, MaxLength - 1 - n.ToString().Length)} {n}";

    // Never between the two halves of a surrogate pair.
    private static string Cut(string text, int length)
    {
        if (text.Length > length)
        {
            text = text[..(char.IsHighSurrogate(text[length - 1]) ? length - 1 : length)];
        }

        return text.Trim();
    }
}
