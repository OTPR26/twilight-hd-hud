# Mod Compatibility

## Dawnlight

Twilight HD and Dawnlight intentionally share several Dusklight HUD hooks.
They can coexist because their responsibilities and hook order are distinct:

The v1.5.1 compatibility review used Dawnlight **v2.3.3**.

- Twilight HD supplies TPHD artwork, menu presentation, prompts, and control behavior.
- Dawnlight's HUD Layout Editor supplies the user's final gameplay-HUD positions.
- Dawnlight restores shared native HUD state at pre-draw priority `+100`, Twilight
  HD HUD styles at normal priority, and Dawnlight applies saved positions at
  pre-draw priority `-100`.

Do not move Twilight HD's shared Meter Draw, Gauge Screen, or Minimap hooks
outside normal priority without testing both mods together. Do not permanently
reset shared pane positions after Dawnlight's final layout pass.

### Release checklist

For every release that changes gameplay HUD drawing, minimap layout, gauges,
button prompts, or item slots:

1. Review the shared hook priorities in the current Dawnlight release.
2. Test both mods enabled with Twilight HD before Dawnlight in the mod list.
3. Repeat with Dawnlight before Twilight HD.
4. Confirm Dawnlight position changes remain visible for hearts, buttons, rupees,
   minimap, oil/oxygen/lantern meters, and third-item HUD elements.
5. Confirm Twilight HD menus, button artwork, touch controls, and item behavior
   remain functional.

The compatibility claim applies to released versions that pass this checklist;
future Dawnlight changes may require a new review.

## Twilit Essentials: Skills menu

The HD Skills presentation supports Twilit Essentials 2.8.4's Flurry Rush entry.
Essentials has no public Skills service: it augments `getSkillNum()`, overrides
localized message IDs 1730 (name), 1731 (description), and 1732 (Skill Seven),
and privately tracks/draws an extra row using the seventh native row.

The adapter requires Essentials' published Collection service, exactly one
additional skill relative to the save's native unlock count, matching menu
count, and a nonempty name resolved through `dMsgString_c` (the plain BMG
lookup bypasses message overrides). It does not call Essentials' private
symbols or change its unlock/save/combat state. Unknown additions retain the
native-menu fallback. These message IDs are an observed 2.8.4 contract, not a
versioned Skills API; review them when testing future Essentials versions.

The extended selection belongs to the HD overlay and never enters the game's
seven-element arrays. Its `_move` pre-hook handles input before either mod's
`wait_move` hook, avoiding dependence on their registration order. The native
seventh pane is hidden while the overlay is active because Essentials draws
it directly from its cursor hook. Flurry Rush uses a text-only parchment
panel; the seven original skills retain their artwork.

Validated on macOS with Dusklight 2.0.3 and Essentials 2.8.4: eight rows,
Flurry Rush and native descriptions, mouse selection, Back, reopen, and the
seven-row layout with Flurry Rush disabled. Automated checks cover zero to
seven native unlocks, independent eighth selection, D-pad press/release and
bounds, Back, unknown additions, and archive-loading guards. Physical
controller and other-platform live tests remain outstanding.
