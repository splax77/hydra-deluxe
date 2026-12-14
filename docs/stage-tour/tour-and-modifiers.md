# Stage Tour: tours and run modifiers

This page says how a tour (the game's campaign mode) runs, and what every run modifier does. A run modifier is an item or rule that changes play for the rest of a tour or a song: Inspirations, Consumables, Boss mods and Debuffs. Everything here was read from the game's own decompiled code, the same way as the [main page](README.md#where-this-comes-from).

The scouts' full reports are in `findings\` in the work folder the main page names: `pass5-campaign*`, `pass6-campaign*`, `pass5-modifiers*` and `pass6-modifiers*`. Each claim names its method and its RVA (the method's address inside `GameAssembly.dll`). A claim marked **inferred** follows from code that was read but not line by line. A claim marked **unverified** was written by a scout and no checker confirmed it. A claim marked **unknown** was not settled.

The game calls its money "currency" in the code and "stars" on screen. This page calls it stars. It is not the same thing as the star rating of a song in [section 4](README.md#4-scoring).

## 1. How a tour runs

### The tour's states

A tour moves through five states (`TourGameState`, a byte at `Tour` +0x48): Lounge 1, SongSelect 2, PostSong 3, Win 4 and Fail 5. `Tour.NextGameState` (0x4A378A0) moves between them. SongSelect goes to Lounge. Lounge goes to PostSong, and clears the per-song random counters. PostSong ends the round. The names are the game's; what each screen is called in the menus was not read.

**After each song.** From PostSong, `NextGameState` sets both shop restock counters back to 0. It then adds 1 to the round (`TourStats.Round`, +0x42) and to the song index (`TourStats.SongIndex`, +0x44). When the round reaches the venue's song count, the round goes back to 0, the crowd desires are cleared and the venue number (`TourStats` +0x41) goes up by 1. A venue is a group of songs played in one place. When the venue number reaches the number of venues, the tour is won (state 4). Otherwise the next state is SongSelect (2).

**A fail ends the tour at once.** A song whose `ResultStats.Failed` (+0x31) is true sends the tour straight to Fail (5) (`Tour.FinishSong`, 0x4A33570). No other fail rule was found in this code. Whether the menu's own save-and-exit path ends a tour as a fail is **unknown**: `CampaignPanelMenu` calls `CampaignState.FinishActiveTour`, which was read only by name when this was written.

### Starting a tour

`Tour.Initialize` (0x4A36770) stores the random seed (+0xA8), the difficulty (+0x31) and the chosen Inspiration level (+0x38). It writes the level's index to `TourStats` +0x48, which the dump names `TourSize`. `Tour.TourLevel` reads it as Debut 0, Skilled 1, Professional 2 or Legend 3. It then creates the chosen starting Inspiration, works out the goal modifier (below) and rolls both shops once. The starting stars are never set here, so they stay at 0 (**inferred**: no write to `TourStats` +0x6C in `Initialize` or in `TourStats..ctor`; code elsewhere was not searched).

**Three campaign types.** `CampaignType` is Shred 0, Beats 1 and Gamepad 2. Each has its own definitions file: `ShredDefinitions.asset`, `BeatsDefinitions.asset` and `GamepadDefinitions.asset` (const strings in `CampaignState`).

**Which instruments can play a tour.** `TourHelper.CreateCampaignTrackData` (0x4A2F270) builds a guitar track for guitar and rhythm (instrument values 0 and 2), a drum track for four-lane and pro drums (20 and 21), and a pad track for the two pads (30 and 31). Any other instrument throws "Unsupported instrument". So vocals (50) and harmony (51) cannot play a tour.

**The tour's starting numbers.** `TourStats..ctor` (0x4C65A10) sets these before any modifier runs.

| Field | Default | Offset |
|---|---|---|
| Inspiration shop size | 3 | +0x10 |
| Consumable shop size | 3 | +0x14 |
| Most Inspirations held | 5 | +0x18 |
| Most Consumables held | 3 | +0x1C |
| Songs offered per pick | 3 | +0x20 |
| Crowd desires per song | 3 | +0x24 |
| Stars per finished crowd desire | 5 | +0x28 |
| Base restock cost | 5 | +0x2C |
| Extra cost per restock | 5 | +0x30 |
| Goal percentage modifier | 100 | +0x94 |

**The goal modifier.** `Tour.RecalculateGoalModifierPercentage` (0x4A38C20) sets the goal percentage modifier to `max(1, 100 + sum)`. The sum adds `GetGoalPercentageModificationAmount` from every held Inspiration, every held Consumable and the current Boss mod. It runs in `Initialize`. Its other callers, such as buying and selling, were not opened. Where the game reads the modifier was not found.

**The score threshold multiplier.** `InspirationLevelDefinition.ComputeScoreThresholdMultiplier(venueIndex)` (0x4A51C40) is `h × max(0, venueIndex − 2)² + (i + m^venueIndex − 1)`. The three values `m`, `i` and `h` belong to each Inspiration level and live in asset files that were not read. No caller was found. That it scales a goal per venue is **inferred** from its name only.

### How the three songs are offered

**The target gets harder through the tour.** `TourSongSelector.GetTargetIntensity` (0x4A31200) returns `min + ((songNumber − 1) ÷ (totalSongs − 1)) × increase`. Intensity is the song's difficulty rating for the instrument. `min` and `increase` come from the campaign's song selection definition, which is asset data and was not read. With one song or fewer the target is just `min`.

**Songs near the target are more likely.** `GetSelectionWeight` (0x4A31120) gives a song of intensity `i`, with target `t` and spread `s`, the weight `exp(−(i − t)² ÷ (2s²))`. That is a bell curve centred on the target. A song at or above the "extreme" intensity gets weight 0 until a set song number. On a boss gig its weight is multiplied by a boss factor. A song with weight 0 or less is dropped (`PickSongs<object>`, 0x12642E0). All these numbers are asset data.

**Picking.** `PickSongs` fills the offer by repeated weighted draws (`PickMatching` 0x12630D0, `PickWeightedIndex` 0x1265180). On a boss gig it first picks one song above the target but within a boss limit (`IsAboveTargetWithinBossLimit`, 0x4A31250). It then swaps songs until at least one offered song is close to the target (`EnsureOneInAcceptableRange` 0x1261D70, `IsInAcceptableRange` 0x4A31290). The exact order of these steps is **inferred** from the call order.

**Song intensity.** `GetIntensity` (0x4A308A0 and 0x4A30560) reads the song's rating for the instrument and difficulty. For several instruments it takes the average or the highest. The rating code itself was not read line by line.

**A boss gig is the last song of a venue.** The song-pick routine compares the round with the venue's song count minus 1 (`SongSelectionSubMenu.LoadRoutine.<Begin>d__6.MoveNext` 0x4C10810; `TourHelper.GetVenueInfo` 0x4A2FA90).

**When a song is chosen,** the same routine loads the chart, builds the crowd desires and, on a boss gig, a Boss mod. It then removes songs from the pool and sets the current song. Which songs it removes, when the definition's "remove all offered songs" flag is off, is **unknown**.

### Crowd desires, Boss mods and Debuffs

A crowd desire is a goal for one song, such as a high score or a number of notes hit in Stage Power. The game has 19 of them (`ActorFactory` registers one factory per id). The song-pick routine draws them from the campaign's list with `UnityEngine.Random.Range`, with no repeats. The count is `TourStats.CrowdDesireCount` (3 by default), minus 1 on a boss gig. A desire is kept only when a virtual check on it returns true; that check was not named.

**The Boss mod.** `Tour.CreateBossMod` (0x4A32D70) picks one at random with `UnityEngine.Random.Range`. In the last venue it picks among the "Finale only" mods; in every other venue among the rest. It first rules some out so they cannot clash with the crowd desires:
- Brain Drain, when a desire needs Stage Power (predicate 0x4A3FF50).
- All Your Base Score, when no desire is a high score (0x4A40010).
- Finale All Taps, when a desire needs strummed notes (0x4A40060).
- Finale All Strums, when a desire needs taps or HOPOs (0x4A40100).

That a "Finale_" id matches the "Finale only" flag is an assumption: the flag is asset data.

**Debuffs ride on crowd desires.** A debuff is a lasting penalty for the rest of the tour. After the desires are built, the song-pick routine gives the first `TourSize` desires one random debuff each, with no repeats (`CrowdDesire.SetDebuff`). So a Debut tour gets none and a Legend tour gets up to three. After the song, `Tour.ApplyDebuffs` (0x4A31310) applies the debuff of every desire that was not completed. A finished desire with no debuff pays 5 stars instead (`Tour.FinishSong`). What each debuff does is in [section 2](#debuffs).

### What finishing a song does

`Tour.FinishSong` (0x4A33570) does these steps, in this order:
1. It clears the player's profile modifiers.
2. It throws an error unless the result holds exactly one player.
3. It adds the result to the tour's song results.
4. It copies the tour's star trackers into the result.
5. It adds the song's pay and the crowd desire rewards to the stars.
6. It adds the song's score, missed notes, Stage Power activations and broken 500-note streaks to the tour totals. It overwrites the final streak and keeps the highest streak.
7. It marks every held item and writes their statistics to the save.
8. It applies cosmetics and achievements and adds tour experience.
9. For a song that was not failed, it rolls both shops again, applies the debuffs, applies the song's unlock progress, and moves to the next state.

A failed song skips step 9 and goes straight to Fail. It still runs steps 1 to 8, so a failed song still pays.

### How much a song pays

**The song's score is compared with an expected score.** `FinishSong` works out the expected score with `SongRewardCalculator.GetExpectedSongScore` (0x4A539E0). The song's score divided by it, clamped to 0 to 1, is the song's percent. If the expected score is 0 the percent is 0.

**The expected score.** It is the song's base score × (start + one step per earlier song). The base score is `TourStats.CurrentBaseScore` (+0x34), from the song's campaign track data. The start depends on difficulty: Beginner and Easy 2.5, Medium 3.4, Hard 4.4, Expert and Expert+ 5.0. Add 0.1 × the tour size (0 to 3). The steps depend on the tour size:

| Tour size | Step on an even song index | Step on an odd song index |
|---|---|---|
| Debut (0) | 0.1 | 0.1 |
| Skilled (1) | 0.1 | 0.2 |
| Professional (2) | 0.2 | 0.2 |
| Legend (3) | 0.2 | 0.3 |

**Seven milestones turn the percent into stars.** `SongRewardCalculator` keeps this table (static constructor, 0x4A53B60). `GetCurrentProgress` (0x4A53830) finds the row, and `ScoreMilestone.CalculateStarProgress` (0x4A531E0) works out how far through the row the percent is. That share of the row's stars is added to its start and rounded down. At 100% or more the song earns 50 stars.

| Score percent from | to | Stars at start | Stars at end |
|---|---|---|---|
| 0% | 70% | 0 | 15 |
| 70% | 75% | 15 | 20 |
| 75% | 80% | 20 | 30 |
| 80% | 85% | 30 | 40 |
| 85% | 90% | 40 | 45 |
| 90% | 95% | 45 | 47 |
| 95% | 100% | 47 | 50 |

The rounding down is a floor: the unnamed helper at 0x952410 is the target of `System.Math.Floor` (0x46D9070).

**The pay is the stars times a multiplier, rounded up.** `FinishSong` and `TourSongResult.PopulateRewards` (0x4A30330) store `ceiling(stars × multiplier)` in `TourSongResult.CurrencyRewarded` (+0x20). The helper at 0x9522A0 is the target of `System.Math.Ceiling` (0x46D8CD0). The multiplier is 1 unless an item changes it through `Actor.GetTourStarsMultiplier`, so the rounding up matters only then.

**A worked example.** Hard, Skilled tour, the third song (song index 2), base score 100,000. Start is 4.4 + 0.1 = 4.5. Index 0 is even and adds 0.1; index 1 is odd and adds 0.2. So the expected score is 100,000 × 4.8 = 480,000. A score of 400,000 is 83.3%, in the 80 to 85 row. That is 0.667 of the way through it, and 0.667 × (40 − 30) = 6.67, so 30 + 6 = 36 stars. With a multiplier of 1 the song pays 36, plus 5 for each finished crowd desire that has no debuff.

**Where the stars are counted.** `TourStats.AddCurrency` (0x4C657F0) adds to the current stars (+0x6C). It also adds to the "earned" total (+0x70) when asked, and to one of three per-song trackers by reason: pedal (Inspiration), consumable or boss mod.

### The shop

The shop sells Inspirations and Consumables for stars. It is rebuilt from scratch on every roll (`ShopContainer.RollInspirations` 0x4A2E910, `RollConsumables` 0x4A2E830, both call `Roll` 0x11C0990).

**Rarity tables.** Each item has a rarity: Common 0, Uncommon 1, Rare 2 or Challenge 3 (`ActorRarity`). `ShopContainer..cctor` (0x4A2E9F0) builds four tables, read from the raw machine code:

| Table | Common | Uncommon | Rare |
|---|---|---|---|
| Inspirations, normal | 0.6667 | 0.2778 | 0.0555 |
| Inspirations, lucky | 0.3333 | 0.5555 | 0.1112 |
| Consumables, normal | 0.8333 | 0.1667 | none |
| Consumables, lucky | 0.6667 | 0.3333 | none |

`Roll` puts an item in a bucket only when its rarity is below the table's length. So Rare and Challenge Consumables never appear in a shop, and Challenge Inspirations never do either.

**One roll.** For each shop slot, `Roll` draws a percent from the tour's `Shop_Rarity` random counter and walks the table until the draw is covered. If that bucket is empty it steps down one bucket, wrapping to the last, until it finds items. If every bucket is empty it stops, so a shop can hold fewer items than its size. It then picks an item from the bucket with the `Shop_Item` counter and removes it, so no item appears twice in one roll. The price is a random whole number from the item's lowest to highest base cost, drawn with the `Shop_Cost` counter.

**What can be in the pool.** `Tour.RollInspirationShop` (0x4A39AE0) offers only Inspirations that are unlocked on the save and not already held. `Tour.RollConsumableShop` (0x4A39670) skips held Consumables and any charm whose colour the tour cannot use (`Tour.IsCharmColourAvailable`, 0x4A37500). Only the Yellow, Blue and Orange charms are ever tested. On a Shred tour a charm needs its lane to exist: an Easy guitar tour never sees Blue or Orange charms, and a Medium one never sees Orange (`InspirationUtility.GetMaxColorIndex`, 0x4C60DB0). On a Gamepad tour only the Yellow charm is tested, and it needs the five-lane pad. A Beats tour accepts every charm.

**Normal or lucky.** Every call found by name passes "not lucky": `Tour.Initialize`, `Tour.FinishSong`, `TourContainer` and `ShopMenu.RestockShop`. The Consumable Upgraded Restock rolls both shops with "lucky" set (`UpgradedRestock.Use`, 0x4CC48A0, calls `ITour` slots 12 and 13, `RollInspirationShop` and `RollConsumableShop`, with the argument 1). Whether any other item does is **unverified**.

**Buying.** `ShopMenu.Buy` (0x4C074C0) refuses when the player has too few stars or already holds the most items of that kind. A purchase takes the price off the stars, never below 0 (`TourStats.RemoveCurrency`), marks the tour as having made a purchase, removes the item from the shop and works out the goal modifier again.

**Selling.** `ShopMenu.Sell` (0x4C099A0) removes the item and pays its sell price, counted as earned. The sell price is `(int)(lowest base cost × 0.8)`, with the fraction cut off (`ItemActorDefinition.SellCost`, 0x4A52AB0).

**Restocking.** A restock rerolls one shop. Its price is restock count × 5 + 5 with the default numbers, so 5, then 10, and so on, per shop (`ShopMenu.GetRestockCost` 0x4C07B50; `TourStats.ConsumableRestockCost` 0x4C65AF0). The price rule was confirmed by the first checker only; the second did not re-open it. A held Consumable with the "free restock" flag is used up instead of paying (`TourHelper.FirstFreeRestock`, 0x4A2F990; the Free Restock Consumable). Every roll adds 1 to that shop's restock count. `Tour.Initialize` sets both counts back to 0 right after its opening roll, and `NextGameState` sets them to 0 again at PostSong, after the roll that follows each song. So the first restock after either roll costs 5.

### The tour's final score

`Tour.FinishTour` (0x4A344A0) multiplies the tour's total score on a win. The difficulty multiplier is 1.5 for Medium, 2 for Hard, 3 for Expert and 1 for anything else, Expert+ included. The size multiplier is 1 for Debut, 2 for Skilled, 3 for Professional and 4 for Legend. The result is stored back into `TourStats.TotalScore` (+0x50).

`Tour.get_FinalScore` (0x4A3A9A0) applies the same two multipliers each time it is read. So after a win, a read of the final score multiplies a second time. Whether the results screen reads it before or after `FinishTour` is **unverified**.

### Finishing a tour

`Tour.FinishTour` (0x4A344A0) runs these steps:
1. On a win, every held Inspiration is marked on the save as a starting choice for later tours (`InspirationProgress.UnlockAsStarterPedal`).
2. On a win, the total score is multiplied as above.
3. On a win, if the starting Inspiration's saved level equals the tour's level index + 1, the game tries to raise it one level (`InspirationProgress.TryIncreaseLevel`; what that method checks was not read). A cosmetic for that Inspiration unlocks either way.
4. On every end, the tour-end unlock progress runs (below).
5. On every end, the save's stats update: tours finished, won or failed, the highest tour score and the total stars earned. A record of the tour goes into the tour history.

`CampaignState.FinishActiveTour` (0x4A2C640, body 0x4A3CC50) calls `FinishTour`, deletes the slot's tour file and saves the slot. A tour that ends in any state other than Win counts as failed in the stats, because `FinishTour` tests only for Win. The tour history is not written to the save file. The save and tour files are covered on the [data and saves page](data-and-saves.md).

### Unlocks

Most Inspirations start locked. `CampaignSave..ctor` (0x4A2B4F0) creates one tracker per Inspiration unlock: a checkbox done once, a count, a list of unique ids, or a time.

**After each song that was not failed,** `Tour.ApplyPostSongProgression` (0x4A31480) adds the song's numbers to these trackers. All of this was read by the second checker.

| Inspiration | Needs | What counts |
|---|---|---|
| Hedged Bet | 2,000 | notes hit inside Stage Power phrases |
| XOXO | 100 | times the crowd energy bar was filled |
| Threes Please | 10,000 | Stage Power meter units earned |
| Free Points | 50,000 | notes hit |
| Loyalty Card | 10,000 | notes hit |
| Cost of Business | 1,000 | stars paid by songs |
| Stonks | 300 | Stage Power phrases completed |
| Worth | 50,000,000 | score earned while Stage Power was off |
| Prismatic | 50 | songs whose longest streak reached half the chart's notes |
| Whiplash | 100 | crowd desires completed, on Skilled tours or higher |
| Magic Money | done once | 200 stars or more held after a song, on Skilled tours or higher |
| Last Digit Trick | a time | time in songs |
| On the Brink | a time | time with crowd energy in the red zone |
| Toogle Bot | 900 seconds | time in Stage Power |
| Buffoonery | done once | more than four broken 500-note streaks in the tour so far |

The required counts come from `CampaignSave..ctor`, as read by the first campaign checker. The modifiers checker also read the 900 seconds for Toogle Bot (the double 900 at 0x62D2F78). The two other timed requirements were not decoded.

**At the end of a tour,** `Tour.ApplyPostTourProgression` (0x4A32330) runs once. A win does the unlocks of its own level and of every lower level:

| Win at | Unlocks |
|---|---|
| Debut or higher | cosmetic 0xB and an achievement |
| Skilled or higher | Risky Business, cosmetic 6 and an achievement |
| Professional or higher | Triple Threat, cosmetic 5 and an achievement |
| Legend | cosmetic 0x34 and an achievement |

Every win also unlocks Double Time, and unlocks Glass Cannon when the tour missed fewer than 100 notes. A win at Skilled or higher adds the starting Inspiration's id to Noteworthy's list, which needs 5 ids. A failed tour unlocks Enhanced Security. On any end, more than 7 Consumables used unlocks Item Machine, more than 29 Stage Power activations unlocks Hyperdrive, and a highest streak of 300 or more counts 1 toward Strike Bowler (100 needed).

Some songs, matched by id, unlock cosmetics or achievements when played in a tour. The list is in `findings\pass6-campaign-check.md`.

### Random numbers

**Most of a tour's randomness is seeded, so it repeats.** `Tour` keeps a start seed (+0xA8) and three sets of named counters: for the whole tour (+0xB0), per venue (+0xB8) and per song (+0xC0). `RngGetNextPersistent` (0x4A394F0), `RngGetNextPerVenue` (0x4A393F0) and `RngGetNextPerSong` (0x4A392E0) each take a name, mix its counter with the seed, and count up. The per-venue call also mixes in the venue number, and the per-song call mixes in the venue number and the round, through a different noise function (`SquirrelNoise5.Noise3D`). The per-venue counters are cleared when the venue changes. So a venue's shop is the same each time it is replayed from the same seed. The shop uses the per-venue counters.

**Some picks are not seeded.** The crowd desire pick, the Boss mod pick and the debuff pick use `UnityEngine.Random`, the engine's own generator. The song offer uses a random function the menu passes in, which was not traced.

## 2. Run modifiers

There are four families. An Inspiration is bought or chosen and lasts the whole tour. A Consumable is used once. A Boss mod is set for the boss gig at the end of a venue. A Debuff is a lasting penalty from a failed crowd desire. `ActorFactory` registers 50 Inspirations, 19 Consumables, 31 Boss mods and 19 crowd desires, one factory per id.

The scoring modifiers are summed up in [section 4](README.md#4-scoring) of the main page, and the ones that touch activations in [section 3](README.md#3-activations-drum-fills). The tables below give every modifier with its citation. Where a row differs from the main page, the row is the later reading and says so.

### How a modifier hooks into the engine

**Every Inspiration, Consumable and Boss mod is an "actor".** They all derive from the class `Actor`, which has about 50 hooks with do-nothing defaults. A hook is a method the engine calls at a set moment, such as song start, a note hit or a miss. Examples are `OnSongStart` (slot 5), `GetScoreForDrumNoteHit` (12), `CanBreakStreak` (14), `GetPhraseBonusUnits` (37), `CanStarPowerBeActivated` (38), `CanStarPowerManuallyDeactivate` (39), `GetTourStarsMultiplier` (49) and `GetGoalPercentageModificationAmount` (50). A modifier overrides only the hooks it needs. The slot list is in `dump.cs` under `RebirthCommon.Engine.Actor`.

**Every item has an on/off flag,** `Actor.IsActive` (+0x28). Boss mods such as Consumed and Short Circuit switch other items off with it.

**Where the numbers sit.** Many modifiers return a constant from a hook. Others change the engine's own fields at song start. On `EngineConfig` these are the base note score (`BaseNoteScore`, +0x68), the notes per multiplier step (`_multiplierInterval`, +0x6C), the lowest and highest multiplier (+0x70, +0x74), `NoteScoringRepeatAmount` (+0x7C) and `NoteMissMultiplier` (+0x80). On the Stage Power meter (`StarPowerProvider`) they are the extra capacity (`BonusUnits`, +0x10), the Stage Power bonus tenths (+0x64) and the extra units per phrase (+0x68). The crowd energy bar (the game's health bar) has its own extra capacity too. The offsets on `EngineConfig` were not re-checked, except `BaseNoteScore` at +0x68, which `dump.cs` shows (line 982183).

### Which modifiers can allow or stop Stage Power

**Only two modifiers use the Stage Power check.** In `dump.cs` only Plan Ahead overrides `CanStarPowerBeActivated` (`BossPlanAhead`, 0x4CB3BA0), and only Killswitch overrides `CanStarPowerManuallyDeactivate` (`InspireKillswitch`, 0x4CBF600). Every other actor allows a deploy and refuses a manual stop.

**How the check runs.** `BaseMeter.RunActorCheck` (0x4C9D220) asks the Boss mod first, without testing its on/off flag. It then asks every Inspiration that is on, then every Consumable that is on. The first answer that differs from the expected one wins.

**When it is asked.** `StarPowerProvider.UpdateStarPower` (0x4CAEE30) asks once per engine update, only when the deploy input is new and the button or tilt is held. With Stage Power off, it asks whether to deploy. With Stage Power on, it asks whether to stop. An activation requested through `RequestActivation` skips the check, so Driving Automatic is not limited by Plan Ahead (**inferred** from the update's call order). Whether the drum activation note ever asks the check is **unverified**; the main page's [section 3](README.md#3-activations-drum-fills) says it bypasses Plan Ahead and Killswitch.

### Boss mods

The "finale" version is the stronger one the last venue uses. Its constructor takes a flag, stored at +0x38. Ten Boss mods do nothing but return a chart flag from `GetModifiers`, and the chart loader does the rest.

| Boss mod | What it does | Citation | Label |
|---|---|---|---|
| Green Yellow Flip | Chart flag `GYFlips` (2) | `BossGreenYellowFlip.GetModifiers`, 0xB04C80 | |
| Red Blue Flip | Chart flag `RBFlips` (4) | `BossRedBlueFlip.GetModifiers`, 0xC7D690 | |
| Improper Phrasing | Chart flag `ImproperPhrasing` (8). Its class also holds `MAX_PHRASE_EXTENSION = 3`, which it never reads. | `BossImproperPhrasing.GetModifiers`, 0xB96070 | the constant is **unverified** |
| Reflection | Chart flag `MirrorNotes` (16) | `BossReflection.GetModifiers`, 0x9F18F0 | |
| Shift Down | Chart flag `ToTheLeft` (32) | `BossShiftDown.GetModifiers`, 0xC4AD10 | |
| Shit Up | Chart flag `ToTheRight` (64). The id is the game's own spelling. | `BossShitUp.GetModifiers`, 0x9F1900 | |
| Finale Wicked Mode | Chart flag `NoteShuffle` (128) | `BossWickedMode.GetModifiers`, 0xCFAA30 | |
| Finale All Strums | Chart flag `AllStrums` (256) | `BossAllStrums.GetModifiers`, 0xF6C530 | |
| Finale All Taps | Chart flag `AllTaps` (1024) | `BossAllTaps.GetModifiers`, 0x12F83C0 | |
| Finale Double Notes | Chart flag `DoubleNotes` (8192) | `BossDoubleNotes.GetModifiers`, 0xD2C070 | |
| All Your Base Score | At song start the base note score becomes ceiling(base × 0.75). So 50 points per gem becomes 38, not the 37 the main page gives. The rounding helper at 0x9522A0 is the target of `System.Math.Ceiling`. | `BossAllYourBaseScore.OnSongStart`, 0x4CB3550 | |
| Brain Drain | At song start it switches off every Stage Power phrase of the player's meter, on any instrument, so no phrase can pay out. | `OnSongStart`, 0x4CB35D0 | |
| Xtra Xtra | Shares Brain Drain's song start. Every note hit also adds 1 unit to the Stage Power meter. | `OnSongStart` 0x4CB35D0, `OnNoteHit` 0x4CB47A0 | |
| Consumed | Switches off every Consumable at song start and back on at song end. | `OnSongStart` 0x4CB3780, `OnSongEnd` 0x4CB3600 | |
| Double Trouble (finale: Triple Trouble) | Crowd energy lost per note × 2, or × 3 on the finale version. | `GetNoteHealthLoss`, 0x4CB38B0 | that the id `Finale_TripleTrouble` is this class's finale version is **inferred** from the id list |
| Driving Automatic | Deploys Stage Power the moment it becomes available. | `OnStarPowerAvailable`, 0x4CB3900 | **unverified** |
| Fading Star (and finale) | Every missed note drains 2 units from the Stage Power meter, or 5 on the finale version. | `OnNoteMiss`, 0x4CB3960 | |
| Jackal (and finale) | Notes refill crowd energy only while the streak is at least 10, or 20 on the finale version. | `CanGainHealthFromNotes`, 0x4CB39E0 | |
| Pick Pocket | Every missed note takes 1 star from the tour. | `OnMiss`, 0x4CB3AF0 | |
| Poisonous Crowd | A miss adds 1 to a counter; when it reaches exactly 2, the crowd energy bar loses 1 unit of capacity. A hit resets the counter, so a run of misses cuts the capacity once. | `OnMiss` 0x4CB3CC0, `OnHit` 0x4CB3C80 | |
| Poisonous Stage | The same, on the Stage Power meter's capacity. | `OnMiss` 0x4CB3DC0, `OnHit` 0x4CB3C80 | |
| Short Circuit (and finale) | At song start it switches off one Inspiration, or two on the finale version, picked at random with no immediate repeat. | `OnSongStart`, 0x4CB3E40 | the random source is **inferred** |
| Sus Pains | While any sustain is held, it drains 1 crowd energy unit every 250,000 µs (a quarter second). When the last sustain ends, it drains 1 more if more than half that time has passed since the last drain. | `.ctor` 0x4CB4460, `OnTimeUpdate` 0x4CB4360, `OnSustainEnd` 0x4CB41D0 | |
| Tick Tock | After a note crosses the strike line, it drains 1 crowd energy unit, at most once a second. | 0x4CB4560, 0x4CB4520, 0x4CB45A0, `.ctor` 0x4CB46A0 | **unverified** |
| Plan Ahead | Allows only three Stage Power deploy checks per song; the fourth and later are refused. Every check counts, including one made by Instant Gratification. | `CanStarPowerBeActivated` 0x4CB3BA0, `OnSongStart` 0x4CB3BB0 | |
| Not My Tempo | Overrides no hook. When the song starts, the tour menu sets the song speed to (venue + 21) × 5 percent: 105% in the first venue, 110% in the second, and so on. | `TourTimelineMenu.EnterSong`, 0x4BF77B0 | that this value becomes the song's speed is **unverified** |
| Finale Speed Demon | Overrides no hook. The same menu code sets the song speed to 125%. | `TourTimelineMenu.EnterSong`, 0x4BF77B0 | that this value becomes the song's speed is **unverified** |

### Debuffs

A debuff is not an actor. `DebuffApplicator` keeps a table of 14 debuffs keyed by a text id, such as `Campaign.Debuff.PowerPhraseExtraLength` (static constructor, 0x4A50A10). `ApplyDebuff(id, tour)` (0x4A50080) runs one. Each adds a fixed step to a field of `TourStats` once, so the penalty lasts the rest of the tour and stacks.

| Debuff | Step | Field | Citation |
|---|---|---|---|
| Colour note score reduction: Green, Red, Yellow, Blue, Orange (five entries) | +5 | `PermanentLaneScoreDebuff` (+0xC0), element 1 to 5 | closures `<.cctor>b__8_0` to `b__8_4`, 0x4A593B0 to 0x4A593F0 |
| Crowd energy regen streak requirement | +5 | `DebuffCrowdEnergyRegenStreakRequirement` (+0xB4) | 0x4CB4880 |
| Min streak to earn score | +5 | `DebuffMinStreakToEarnScore` (+0xB8) | 0x4CB48E0 |
| Note miss damage | +1 | `DebuffNoteMissExtraDamage` (+0xA8) | 0x4CB4940 |
| Power phrase extra length | +1 | `DebuffPowerPhraseExtraLength` (+0xA0) | 0x4CB49A0 |
| Reduced max crowd energy | +5 | `DebuffCrowdEnergyCapacityUnits` (+0x98) | 0x4CB4A00 |
| Reduced max octane meter | +5 | `DebuffOctaneMeterCapacityUnits` (+0x9C) | 0x4CB4A60 |
| Reduced power phase reward | +2 | `DebuffOctaneUnitsPerPhrase` (+0xA4) | 0x4CB4AC0 |
| Reduced starting crowd energy | +1 | `DebuffReducedStartingCrowdEnergy` (+0xAC) | 0x4CB4B20 |
| Streak length for multiplier | +2 | `DebuffStreakLenghtIncrement` (+0xB0) | 0x4CB4B80 |

"Octane" is the code's name for the Stage Power meter. What each field does inside the engine was not read in these areas; the main page's scoring table gives the colour, streak and minimum streak effects.

**Which colours can be offered.** `GetAvailableDebuffs` (0x4A50290) drops the Orange colour debuff when the tour's highest colour is below 5. That happens only on guitar and rhythm Easy. It never drops Blue, because the highest colour is never below 3 (`InspirationUtility.GetMaxColorIndex`, 0x4C60DB0). Orange stays on offer on drums. The Blue test looks like an off-by-one (**inferred**). `ApplyRandomDebuff` (0x4A50180) picks from the whole table and does not use this filtered list.

### Consumables

A Consumable is used once. Most write a lasting bonus into `TourStats`, so the effect lasts the rest of the tour. Neon Streak and Boss Modifier have classes but are not in `ActorFactory`'s list of 19 ids, so they may never appear in play (**inferred** from that list).

| Consumable | What it does | Citation | Label |
|---|---|---|---|
| Green, Red, Yellow, Blue and Orange Charm | +15 points on every gem of one colour for the rest of the tour (`PermanentLaneScoreBonuses`, +0x78, elements 1 to 5). Each Item Machine held repeats the +15 once more. | `Use`: Green 0x4CBB170, Red 0x4CC3930, Yellow 0x4CC4940, Blue 0x4CB3280, Orange 0x4CC35F0 | |
| Two Tone Charm | +20 points on each of two different random colours. Each Item Machine held repeats both. | `Use` 0x4CC3E80; picker `InspirationUtility.PickTwoDifferentColorIndices` 0x4C60F60 | |
| Fate's Choice | +40 points on one random colour and +10 to another colour's debuff, so that colour loses 10 points per gem. Item Machine does not repeat it. | `Use` 0x4CBA980 | |
| Fan Club | +10 crowd energy capacity (`BonusCrowdEnergyCapacityUnits`, +0x80). | 0x4CBA8F0 | **unverified** |
| Star Fruit | +5 Stage Power meter capacity (`BonusOctaneMeterCapacityUnits`, +0x84). | 0x4CC3D80 | **unverified** |
| Enhance Equipment | +1 meter unit per Stage Power phrase (`BonusOctaneUnitsPerPhrase`, +0x88). | 0x4CBA870 | **unverified** |
| Super Star | +1 Stage Power bonus tenth (`BonusStagePowerMultiplierTenths`, +0x8C). | 0x4CC3E00 | **unverified** |
| Energy Drink | Fills the Stage Power meter at the next song's start, then is used up. Two do not stack. | `OnSongStart` 0x4CBA500 | that it lasts only one song is **unverified** (`get_AppliesToNextSong`, 0x4CBA700) |
| Phoenix Feather | When crowd energy falls below 34 units, it refills the bar and is used up. | `OnHealthLoss`, 0x4CC3860 | |
| High Tides | Sets a streak goal of ceiling(the song's notes × 0.25). Reaching it once pays 2 × its price in stars. | `OnSongStart` 0x4CBB630, `OnNoteHit` 0x4CBB430 | |
| Opening Act | The first 50 notes scored pay double. The first 55 note hits each add 1 unit to the Stage Power meter. | `GetScoreForNote` 0x4CC33E0, `OnNoteHit` 0x4CC34D0 | |
| Snake Eyes | Pays 2 × its price in stars 40% of the time, and nothing otherwise. Its 5 × price branch can never run, because it tests the same random number after the 40% test failed. | `Use` 0x4CC3BA0; `RngUtil.Probability` 0x4C63200 | |
| Upgraded Restock | Rerolls both shops with the lucky rarity tables. | `Use` 0x4CC48A0 | |
| Free Restock | Pays for one restock instead of stars (its definition has the free restock flag). | `TourHelper.FirstFreeRestock` 0x4A2F990 | |
| Goal Reroll | With no Boss mod, rerolls one random crowd desire. With a Boss mod, rerolls the Boss mod. | `Use` 0x4CBACD0 | |
| Neon Streak | +100 points per note for the first (highest tour streak ÷ 100) seconds of the song. A highest streak of 500 gives 5 seconds. | `Use` 0x4CC3100, `GetScoreForNote` 0x4CC3020 | that the engine clock starts at song start is **unverified** |
| Boss Modifier | Its `Use` only throws `NotImplementedException`. | `Use` 0x4CB3A00 | |

### Inspirations

An Inspiration lasts the whole tour, and several keep a counter from song to song. CLON and Yet Another CLON make copies, which carry an `IsCloned` flag (+0x41).

**Scoring.**

| Inspiration | What it does | Citation | Label |
|---|---|---|---|
| Glass Cannon | +100 points per note. A note-related cause cannot break the streak. The 100th miss fails the song. | `CanBreakStreak` 0x4CBE6F0, `OnMiss` 0x4CBE8B0 | |
| Beyond Capacity | While the crowd energy bar is full, each note gets +half the bar's maximum units. | `GetScoreForNote`, 0x4CBBCA0 | |
| Bless | Each note gets a random 10 to 50 points. On a 1-in-100 roll it also adds 5 units to the Stage Power meter. Both rolls use the same random number, so the meter bonus always comes with exactly 30 points. | `GetScoreForNote` 0x4CBBDD0; `RngUtil.Range` 0x4C632A0 | |
| Free Points | Each note gets +(notes hit so far ÷ 10). | 0x4CBDCD0 | |
| Streak Freak | The same, with the highest streak reached as the count. | 0x4CC0F50, 0x4CC0E60 | **unverified** |
| Loyalty Card | Each note gets +(songs played + 1) × 10. The count rises at song end, except on a copy. | 0x4CBFA20, 0x4CBFAC0 | the song-end count is **unverified** |
| Noteworthy | Scales a note's points by its timing grade: Okay × 0.25, Good × 0.5, Great × 2, Perfect × 3, cut to a whole number. This is an exception to the main page's "the timing grade does not change the points". | `GetScoreForDrumNoteHit` 0x4CBFC00, `GetScoreForJudgement` 0x4CBFC40 | |
| Last Digit Trick | On an even streak the note's points double. On an odd streak the points stay and its crowd energy gain is × 3. | `GetScoreForNote` 0x4CBF7B0, `GetNoteHealthGain` 0x4CBF6C0 | |
| On the Brink | Points × 5 while the crowd energy bar has not failed and holds fewer than 34 units. It does not look at Stage Power, unlike the main page's line. | `GetScore`, 0x4CBFD80 | |
| Toogle Bot | While Stage Power is on, each note pays a quarter of its points. Holding it also makes the engine loop run its "Updating Bot" branch while Stage Power is on. | `GetScore` 0x4CC19D0; `Engine<T>.RunEngineLoop` 0x1C483B0 | |
| Hedged Bet | A note inside a live Stage Power phrase pays × 3. | 0x188AFE0 (drums) | the phrase test is **unverified** |
| Xoxo | Each note whose lanes differ from the last note's adds a growing bonus: 5, then 10, then 15. A note on the same lanes resets it to 0. It also doubles crowd energy gain per note. | 0x188DB10, 0x4CC29E0 | the crowd energy part is **unverified** |
| Whiplash | Doubles the base note score at song start, so a gem pays 100 instead of 50. Each Stage Power phrase also pays 10 more meter units. | `OnSongStart` 0x4CC22F0, `GetPhraseBonusUnits` 0x4CC2240 | the +10 per phrase is **unverified** |
| Self Indulgence | Points × 1.1. Every 10th note costs crowd energy like a miss. | 0x4CC04A0, 0x4CC0530 | **unverified** |
| Enhanced Security | Points × 0.75. Notes neither gain nor lose crowd energy. The bar is full at song start. The run fails at song end below 75% accuracy. | 0x4CBD750, 0x4CBD910, 0x4CBD7F0 | **unverified** |
| Compound Interest | Each song starts with the Stage Power bonus tenths raised by a stored count. Every end of Stage Power adds 1 to both. | 0x4CBD330, 0x4CBD360 | |

**Multiplier and streak.**

| Inspiration | What it does | Citation | Label |
|---|---|---|---|
| Helping Hand | 5 fewer notes per multiplier step. | 0x4CBEE30 | |
| Risky Business | +4 to the lowest and highest multiplier. Notes give no crowd energy. | 0x4CC03F0 | the crowd energy part is **unverified** |
| Triple Threat | +3 to the lowest and highest multiplier and to `NoteMissMultiplier`. | 0x4CC2130 | |
| Worth | +1 to `NoteScoringRepeatAmount`. It also switches off every Stage Power phrase. | 0x4CC2970 | what the repeat amount does is **unknown**; the phrase part is **unverified** |
| Double Time | Each note adds 1 extra to the streak. | 0x4CBD540 | |
| Hyperdrive | While Stage Power is on, each note adds 1 extra to the streak. At song start the Stage Power bonus tenths rise by 20. | 0x4CBEEE0, 0x4CBEFC0 | |
| Strike Bowler | Crowd energy lost per note × 2. Every 10th note adds 5 to the streak. | 0x4CC1390, 0x4CC1460 | the streak part is **unverified** |
| Streak Guard | Starts every song charged. The first streak break is forgiven and uses the charge. The charge comes back after 40 more note hits. | `CanBreakStreak` 0x4CC1090, `OnHit` 0x4CC11E0, `.ctor` 0x4CC1350, `Reset` 0x4CC1360 | |
| Unbreakable | The streak cannot break while Stage Power is on. | `CanBreakStreak`, 0x4CC2160 | |
| Prismatic | When every lane has been hit since the last reset, the streak gets +1. | 0x4CC0180 | **unverified** |
| Threes Please | When every lane has 3 hits, the Stage Power meter gets 1 unit. | 0x4CC17C0 | **unverified** |
| Buffoonery | A missed guitar note adds a lasting per-lane score bonus of round(streak × 0.5 ÷ lanes missed). The drum and pad versions were not read. | 0x4CBC020 | **unverified** |

**Stage Power meter.**

| Inspiration | What it does | Citation | Label |
|---|---|---|---|
| Altered Path | 25 less meter capacity. Each phrase pays 25 more units. | 0x4CBB7C0, 0x4CBB710 | the +25 per phrase is **unverified** |
| Energy Bank | 50 more meter capacity. | 0x4CBD6A0 | |
| Less Is More | 25 less meter capacity, and +20 Stage Power bonus tenths. | 0x4CBF880 | |
| Short And Sweet | Each phrase pays 5 more units. | 0x4CC0670 | **unverified** |
| Magic Money | Each phrase pays (stars held ÷ 5) more units. | 0x4CBFB00 | |
| Stonks | Each phrase pays its counter in extra units. A completed phrase adds 1 to the counter and a failed one takes 2 off, never below 0. A copy applies the loss to every other Stonks instead of itself. | 0x4CC07D0, 0x4CC0700, `OnStarPowerPhraseMiss` 0x4CC0AA0 | only the loss and its floor at 0 were confirmed; the rest is **unverified** |
| Handcrank | While Stage Power is on, every 5th note hit adds 1 unit to the meter. | 0x4CBEB00 | **unverified** |
| Everyone Liked That | Fills the meter when Stage Power starts. | 0x4CBD940 | **unverified** |
| Generation Rock | Every 5 seconds, if a note was hit since the last award, the meter gains 1 unit. | 0x4CBDF90 | **unverified** |
| Instant Gratification | Deploys Stage Power the moment it can, after asking the Stage Power check. | `CheckStarPowerState` 0x4CBF100, `ActivateStarPower` 0x4CBF010 | the body is **unverified**; its call to the check (0x4CAC860) was read |
| Kaboom | When Stage Power starts, it acts on every note that is not in a Stage Power phrase, up to a set time: the current measure plus half of a stored tick value (`IActorHitLogicControl.KaboomNotes`). Then it empties the meter and ends Stage Power at once. | `OnStarPowerActivated` 0x4CBF300; `StarPowerProvider.MarkAsReadyToEmpty` | that the action hits those notes is **unverified** |
| Forward Thinking | When Stage Power starts with a full meter, it ends Stage Power at once and resets the streak softly. | 0x4CBDA60 | which field its state copy changes is **unverified** |
| Killswitch | Allows a manual stop of Stage Power three times in all, showing the stops left. | `CanStarPowerManuallyDeactivate`, 0x4CBF600 | |

**Crowd energy, stars and items.**

| Inspiration | What it does | Citation | Label |
|---|---|---|---|
| Popularity Contest | 100 more crowd energy capacity. | 0x4CBFFC0 | |
| Aura | Every 6 seconds the crowd energy bar gains 1 unit. | 0x4CBB910 | **unverified** |
| Performance Bonus | At song end pays (notes hit × 10) ÷ the song's notes in stars, cut to a whole number. | `OnSongEnd` 0x4CBFE60, 0x4CBFF90 | |
| Cost of Business | Song pay × 1.4, and +20 to the goal percentage modifier. | 0x4CBD490, 0xC8AE50 | **unverified** |
| Easy Street | Song pay × 0.6, and −40 to the goal percentage modifier. | 0x4CBD600, 0x4CBD5F0 | **unverified** |
| Gift Horse | At each song end, if the player holds fewer Consumables than the limit, it adds a random Consumable with no duplicates. | `OnSongEnd`, 0x4CBE2E0 | |
| Item Machine | Overrides no hook. Each one held makes every colour charm and Two Tone Charm apply its bonus once more. | the charm `Use` bodies | |
| CLON | At song start, with two or more Inspirations, copies another non-CLON Inspiration next to itself. It gives up after 30 random tries. | 0x4CBC6D0, 0x4CBCDF0 | **unverified** |
| Yet Another CLON | Copies the Inspiration on its left and puts the copy after itself. | 0x4CC2B90 | **unverified** |

### AutoStagePower is not a tour item

AutoStagePower is a player option (`NoteModifier` bit 17), not a run modifier. The only code that reads it is the vocal hit logic: with it on, the vocal deploy timer runs without singing or the button (`VocalsHitLogic.UpdateHitLogic`, 0x4C7D530). A search of every decompiled method found no drum reader, so on drums it does nothing. Whether the drum menu offers it is **unverified**.

## Still open

These are the points the check files leave open for tours and run modifiers.

**Numbers kept in asset files.** The venue list, the songs per venue, the song intensity settings, item prices and rarities, the three values of each Inspiration level, and the crowd desire definitions all live in Unity asset files. None of them was read.

**How a tour runs.**
- Where the game reads the goal percentage modifier, and which callers besides `Tour.Initialize` work it out again.
- Who calls `ComputeScoreThresholdMultiplier`, and what it scales.
- Whether any item besides Upgraded Restock rolls a lucky shop. Calls made by actors through `ITour` were not searched.
- The restock price rule (5, then 10), which the second checker did not re-open.
- Whether the results screen reads the final score before or after `FinishTour` multiplies it, and so whether a won tour shows a score multiplied twice.
- Which path of `CampaignState.UnloadTourRoutine` finishes a tour and which only unloads it (its flag at +0x30).
- What `InspirationProgress.TryIncreaseLevel` checks.
- Whether anything besides `AddCurrency` and `RemoveCurrency` writes the stars, so whether a tour can start with stars above 0.
- Which songs leave the pool when the "remove all offered songs" flag is off.
- What the crowd desire's keep check tests (an unnamed virtual slot).
- Which random function the song offer uses.
- The required times for the Last Digit Trick and On the Brink unlocks.
- How the tour history is rebuilt after a restart, since it is not in the save file. The file layout is on the [data and saves page](data-and-saves.md).

**Run modifiers.**
- Whether the song speed that Not My Tempo and Speed Demon set really becomes the song's speed, and how many venues there are. The `NoteModifier.SpeedDemon` flag has no reader in the code that was searched.
- Whether the drum activation note asks the Stage Power check, and so whether Plan Ahead and Killswitch apply to drum fills.
- What `NoteScoringRepeatAmount` does, which is all Worth's score effect hangs on.
- What Kaboom does to the notes it walks, and which field Forward Thinking's state copy changes.
- Short And Sweet's per-track edit (`OnSongStartTrack`, 0x188B670 and four siblings).
- Whether the engine clock starts at song start, which decides Neon Streak's window.
- What each debuff field does inside the engine.
- No caller was found for `DebuffColorNoteScoreReduction.ApplyDebuff` (0x4CB4800); the table uses five closures instead.
- Whether the shop can sell Boss Modifier, whose `Use` throws.
- Which Consumables Gift Horse can draw (`ITour` slot 15).
- Every row marked **unverified** in the tables above, written by a scout and confirmed by no checker: Driving Automatic, Tick Tock, Fan Club, Star Fruit, Enhance Equipment, Super Star, Streak Freak, Whiplash's +10 per phrase, Self Indulgence, Enhanced Security, Prismatic, Threes Please, Buffoonery, Short And Sweet, Handcrank, Everyone Liked That, Generation Rock, Aura, Cost of Business, Easy Street, CLON and Yet Another CLON, and the marked parts of other rows.
