# Stage Tour: tours and run modifiers

This page says how a tour (the game's campaign mode) runs, and what every run modifier does. A run modifier is an item or rule that changes play for the rest of a tour or a song: Inspirations, Consumables, Boss mods and Debuffs. Everything here was read from the game's own decompiled code, the same way as the [main page](README.md#where-this-comes-from).

The scouts' full reports are in `findings\` in the work folder: `pass5-campaign*`, `pass6-campaign*`, `pass5-modifiers*` and `pass6-modifiers*`. Each claim names its method and its RVA (the method's address inside `GameAssembly.dll`). A claim marked **inferred** follows from code that was read but not line by line. A claim marked **unverified** was written by a scout and no checker confirmed it. A claim marked **unknown** was not settled.

The game calls its money "currency" in the code and "stars" on screen. This page calls it stars. It is not the same thing as the star rating of a song in [section 4](README.md#4-scoring).

## 1. How a tour runs

### The tour's states

A tour moves through five states (`TourGameState`, a byte at `Tour` +0x48): Lounge 1, SongSelect 2, PostSong 3, Win 4 and Fail 5. `Tour.NextGameState` (0x4A378A0) moves between them. SongSelect goes to Lounge. Lounge goes to PostSong, and clears the per-song random counters. PostSong ends the round. The names are the game's; what each screen is called in the menus was not read.

**After each song.** From PostSong, `NextGameState` sets both shop restock counters back to 0. It then adds 1 to the round (`TourStats.Round`, +0x42) and to the song index (`TourStats.SongIndex`, +0x44). When the round reaches the venue's song count, the round goes back to 0, the crowd desires are cleared and the venue number (`TourStats` +0x41) goes up by 1. A venue is a group of songs played in one place. When the venue number reaches the number of venues, the tour is won (state 4). Otherwise the next state is SongSelect (2).

**A fail ends the tour at once.** A song whose `ResultStats.Failed` (+0x31) is true sends the tour straight to Fail (5) (`Tour.FinishSong`, 0x4A33570). No other fail rule was found in this code.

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

**Restocking.** A restock rerolls one shop. Its price is restock count × 5 + 5 with the default numbers, so 5, then 10, and so on, per shop (`ShopMenu.GetRestockCost` 0x4C07B50; `TourStats.ConsumableRestockCost` 0x4C65AF0). The price rule was confirmed by the first checker only; the second did not re-open it. A held Consumable with the "free restock" flag is used up instead of paying (`TourHelper.FirstFreeRestock`, 0x4A2F990; the Free Restock Consumable). Every roll adds 1 to that shop's restock count, including the opening roll and the roll after each song; both counts go back to 0 after each song round (`NextGameState`).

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

The required counts come from `CampaignSave..ctor`, as read by the first checker; the 900 seconds for Toogle Bot was read by both. The two other timed requirements were not decoded.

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

**Most of a tour's randomness is seeded, so it repeats.** `Tour` keeps a start seed (+0xA8) and three sets of named counters: for the whole tour (+0xB0), per venue (+0xB8) and per song (+0xC0). `RngGetNextPersistent` (0x4A394F0), `RngGetNextPerVenue` (0x4A393F0) and `RngGetNextPerSong` (0x4A392E0) each take a name, mix its counter with the seed, and count up. The per-venue counters are cleared when the venue changes. So a venue's shop is the same each time it is replayed from the same seed. The shop uses the per-venue counters.

**Some picks are not seeded.** The crowd desire pick, the Boss mod pick and the debuff pick use `UnityEngine.Random`, the engine's own generator. The song offer uses a random function the menu passes in, which was not traced.
