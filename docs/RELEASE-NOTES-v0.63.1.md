# HD Remix Enhanced v0.63.1

## Online invitations

You can now receive invitations while hosting or visiting a lobby. Accepting an invitation closes an empty room before joining the new one. If other people are in the room, review the confirmation carefully. Closing a hosted room disconnects its participants. During play or spectating, invitations wait for a safe point and can expire.

## Connections and diagnostics

In a three-person Casual lobby, the two remaining players now keep exchanging lobby traffic when a fighter leaves. Both clients confirm the new seats before the next connection takes over.

After a Casual match, a player moving from spectator to fighter now waits for the correct opponent and route before starting. This prevents an early button press from opening spectator playback in a fighter seat. Round starts also reuse the seed agreed at character selection. Wait for the ping before pressing Start Match and update everyone in the lobby to 0.63.1 for these fixes.

Keep the network route set to Automatic. Casual lobbies check for a reply before starting negotiation. Updated clients can retry over Relay if an automatic route does not return traffic. A missing ping means the client has no usable measurement yet. The game reports a rejected online build separately from a title update mismatch, timeout or disconnection.

A spectator joining after a win now receives the previous input and selection state needed to reconstruct the next match. The updated spectator reader accepts older PM05 and PM06 records. A new PM07 record carries additional state when needed. Older spectators cannot read this record, so update the whole room before rotating fighters.

This patch keeps TU023, online build 4 and protocol 1. A matching 0.63 core uses the same identifiers. Update both clients for the new connection checks and invitation handling. An outdated locally compiled core can have a different compatibility identifier from the version shown in Marquee. The Windows build now refreshes changed inputs even when their original timestamps are older than cached objects.

[Installation](https://github.com/BTr-RJ/HDRemixEnhanced/blob/v0.63.1/docs/INSTALLATION.md) · [Corresponding sources](https://github.com/BTr-RJ/HDRemixEnhanced-Sources/releases/tag/v0.63.1) · [English and Portuguese announcement](https://github.com/BTr-RJ/HDRemixEnhanced/blob/v0.63.1/docs/ANNOUNCEMENT-v0.63.1.md)

netplay-protocol: 1
