using System.Text.Json;
using System.Text.Json.Nodes;

namespace OpenVersus.Server.Core.Access;

/// <summary>The console user's name, which the console plugin sends with its registration (/api/identify: console, consoleName).</summary>
public static class ConsoleNames
{
    /// <summary>Its field in identity:{ip}.</summary>
    public const string Field = "consoleName";
    private const int MaxLength = 64;

    /// <summary>The name in a registration's body, or "" when it is not a console's.</summary>
    public static string Of(JsonObject body) =>
        Text(body["console"]).Length > 0 && Text(body[Field]) is { Length: > 0 and <= MaxLength } name ? name : "";

    private static string Text(JsonNode? node) => node is JsonValue v && v.GetValueKind() == JsonValueKind.String ? v.GetValue<string>() : "";
}
