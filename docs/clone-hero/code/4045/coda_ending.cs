// Clone Hero v1.0.0.4045 (Mono build), decompiled with ilspycmd 11.0.0.9375 (ilspycmd -p -o <empty folder> <dll>) from
// C:\Clone Hero\1.0 old\Clone Hero\Clone Hero_Data\Managed\Assembly-CSharp.dll on 2026-11-26.
// Only the relevant lines are kept, copied unchanged. Names are the game's scrambled names.
// Line numbers in each banner are lines of the per-class files that command writes, not of this file.

// ---- K1 the .mid loader sends each track named events to the events reader : ʻˀʵˁʺʷʳˀʷʻʳ.cs lines 444 to 458 of the ilspycmd output ----
	private static ʷʽʻʻʿʵˀˁʽʳʶ ʸʳʺʽʸˀʲʴʸʾˁ(MidiFile ʺʷʸʼʲˁʿʿˀʾʹ, bool ʲʻʵʵˀˁʸʺʷˀʹ)
	{
		ʷʽʻʻʿʵˀˁʽʳʶ ʷʽʻʻʿʵˀˁʽʳʶ2 = new ʷʽʻʻʿʵˀˁʽʳʶ();
		ʸʳʹʽʼʽʵˀʽʼʺ = ʲʻʵʵˀˁʸʺʷˀʹ;
		IEnumerable<TrackChunk> trackChunks = ʺʷʸʼʲˁʿʿˀʾʹ.GetTrackChunks();
		ʷʽʻʻʿʵˀˁʽʳʶ2.ˀʳˁʻʵʺʻʳˁʸʽ = ((TicksPerQuarterNoteTimeDivision)ʺʷʸʼʲˁʿʿˀʾʹ.TimeDivision).TicksPerQuarterNote;
		ʷʽʻʻʿʵˀˁʽʳʶ2.ˀʻʺʷʾʿʿʻʼʲʿ = ʷʽʻʻʿʵˀˁʽʳʶ2.ˀʳˁʻʵʺʻʳˁʸʽ * ʹʺʽˁʽˁˀʼʶʷʼ.ʳʷʴʺʳʹʷʾʲʷʾ.GetFloatPercent;
		ʸˁʿʿʾʾʷʶʻʻʷ(trackChunks.First().Events, ʷʽʻʻʿʵˀˁʽʳʶ2);
		foreach (TrackChunk item in trackChunks.Skip(1))
		{
			switch (ˀʿʷʹʵʲʵʸʼʳʾ(item.Events))
			{
			case "events":
				ʲʼʵˁˁʲʳʻˁʷʻ(item.Events, ʷʽʻʻʿʵˀˁʽʳʶ2);
				break;

// ---- K2 the .mid track name: the lower-cased track name event, kept when it holds part or is t1 gems, events or beat : ʻˀʵˁʺʷʳˀʷʻʳ.cs lines 375 to 399 of the ilspycmd output ----
	private static string ˀʿʷʹʵʲʵʸʼʳʾ(EventsCollection ʻʿʿʴʳʾˀʻˀʺʲ)
	{
		for (int i = 0; i < ʻʿʿʴʳʾˀʻˀʺʲ.Count; i++)
		{
			if (!(ʻʿʿʴʳʾˀʻˀʺʲ[i] is SequenceTrackNameEvent sequenceTrackNameEvent))
			{
				continue;
			}
			string text = sequenceTrackNameEvent.Text.ToLowerInvariant();
			if (!text.Contains("part"))
			{
				switch (text)
				{
				case "t1 gems":
				case "events":
				case "beat":
					break;
				default:
					continue;
				}
			}
			return text;
		}
		return "";
	}

// ---- K3 the .mid events reader: an exact, untrimmed [coda] stores a coda record on the chart, every time : ʻˀʵˁʺʷʳˀʷʻʳ.cs lines 401 to 442 of the ilspycmd output ----
	private static void ʲʼʵˁˁʲʳʻˁʷʻ(EventsCollection ʻʿʿʴʳʾˀʻˀʺʲ, ʷʽʻʻʿʵˀˁʽʳʶ ʴʼʿʼʺʹʸʲʽʾʽ)
	{
		for (int i = 0; i < ʻʿʿʴʳʾˀʻˀʺʲ.Count; i++)
		{
			if (!(ʻʿʿʴʳʾˀʻˀʺʲ[i] is TextEvent { Text: not null } textEvent))
			{
				continue;
			}
			if (textEvent.Text.Contains("[section ") && !textEvent.Text.Contains("_ENDOFSONG"))
			{
				string text = textEvent.Text.Substring(9, textEvent.Text.Length - 10);
				if (ʽʿʿʿʳˁʼʴʴʶʺ.ʻˀʸʴʵʷʷʾʳʹˀ.TryGetValue(text, out var value))
				{
					ʴʼʿʼʺʹʸʲʽʾʽ.ʼʺʾʼˁʼʹˁˁʷʻ(new ʸʻʲʵˁˁʻʷʳʴʶ(value, (uint)textEvent.AbsoluteTime));
				}
				else
				{
					ʴʼʿʼʺʹʸʲʽʾʽ.ʼʺʾʼˁʼʹˁˁʷʻ(new ʸʻʲʵˁˁʻʷʳʴʶ(text.Replace('_', ' '), (uint)textEvent.AbsoluteTime));
				}
			}
			else if (textEvent.Text.Contains("[prc_"))
			{
				string text2 = textEvent.Text.Substring(5, textEvent.Text.Length - 6);
				if (ʽʿʿʿʳˁʼʴʴʶʺ.ʻˀʸʴʵʷʷʾʳʹˀ.TryGetValue(text2, out var value2))
				{
					ʴʼʿʼʺʹʸʲʽʾʽ.ʼʺʾʼˁʼʹˁˁʷʻ(new ʸʻʲʵˁˁʻʷʳʴʶ(value2, (uint)textEvent.AbsoluteTime));
				}
				else
				{
					ʴʼʿʼʺʹʸʲʽʾʽ.ʼʺʾʼˁʼʹˁˁʷʻ(new ʸʻʲʵˁˁʻʷʳʴʶ(text2.Replace('_', ' '), (uint)textEvent.AbsoluteTime));
				}
			}
			else if (textEvent.Text.Equals("[end]"))
			{
				ʴʼʿʼʺʹʸʲʽʾʽ.ˁʶʲʾʹʻʿʾˁʾʾ((uint)textEvent.AbsoluteTime);
			}
			else if (textEvent.Text.Equals("[coda]"))
			{
				ʴʼʿʼʺʹʸʲʽʾʽ.ʾʹʷˀʼʼˁʽʼʽʾ = new ʻˀˁʸʾʲʹʲʶʸʴ((uint)textEvent.AbsoluteTime, "coda");
			}
		}
	}

// ---- K4 the .chart E-line pattern: the event text is everything between the quotes : ʷʽʻʻʿʵˀˁʽʳʶ.cs lines 92 to 96 of the ilspycmd output ----
	private static string ʵʸʼʳʿʽʹˁʳˁˁ = ʹʵˁʾʸˀʻʾˁʼʷ.ʾʲʶˁʹʵʶʷʷʿʾ('E', "eventtype");

	private const string ʿʺʹʷʾʳʷʲʶʻˀ = "(\"(?<event>[^\\n]*)\"(?=[\\t\\f ]*\\r?\\n))";

	private static readonly Regex ʼˁˁʼˁʼʹʶʴʾʵ = new Regex("\\G\\s*(?<offset>\\d+) = (" + ʵʸʼʳʿʽʹˁʳˁˁ + "\\s+(\"(?<event>[^\\n]*)\"(?=[\\t\\f ]*\\r?\\n)))", RegexOptions.ExplicitCapture | RegexOptions.Compiled | RegexOptions.CultureInvariant);

// ---- K4 the chart's coda property : ʷʽʻʻʿʵˀˁʽʳʶ.cs lines 199 to 199 of the ilspycmd output ----
	public ʻˀˁʸʾʲʹʲʶʸʴ ʾʹʷˀʼʼˁʽʼʽʾ { get; set; }

// ---- K4 the .chart section switch sends [Events] to the events reader : ʷʽʻʻʿʵˀˁʽʳʶ.cs lines 210 to 218 of the ilspycmd output ----
	private int ʴʺʵʽʳʽʶʺʵʸʽ(string ʶʺʳʶʶʹʻʶʽʶʺ, string ʶʸʲʵʽʽʿʴʴʴʴ, int ʳʿʹʺʵʹʷʼʼʸʸ)
	{
		return ʶʺʳʶʶʹʻʶʽʶʺ switch
		{
			"Song" => ˁʸʷʶʳˀʼʹʿʺʳ(ʶʸʲʵʽʽʿʴʴʴʴ, ʳʿʹʺʵʹʷʼʼʸʸ), 
			"SyncTrack" => ʶʾʴʴʻʷʺʾˀʽʴ(ʶʸʲʵʽʽʿʴʴʴʴ, ʳʿʹʺʵʹʷʼʼʸʸ), 
			"Events" => ʽˁʴʾʶˀʿʾʶʿʽ(ʶʸʲʵʽʽʿʴʴʴʴ, ʳʿʹʺʵʹʷʼʼʸʸ), 
			_ => ʻʸˀʴʾˀʲʵʸʿʾ(ʶʸʲʵʽʽʿʴʴʴʴ, ʳʿʹʺʵʹʷʼʼʸʸ, ʶʺʳʶʶʹʻʶʽʶʺ), 
		};

// ---- K4 the .chart events reader: an event text equal to coda stores a coda record, every time : ʷʽʻʻʿʵˀˁʽʳʶ.cs lines 381 to 440 of the ilspycmd output ----
	private int ʽˁʴʾʶˀʿʾʶʿʽ(string ʶʸʲʵʽʽʿʴʴʴʴ, int ʳʿʹʺʵʹʷʼʼʸʸ)
	{
		uint num = 0u;
		while (true)
		{
			switch (ʶʸʲʵʽʽʿʴʴʴʴ[ʳʿʹʺʵʹʷʼʼʸʸ])
			{
			case '\t':
			case '\n':
			case '\r':
			case ' ':
			case '{':
				ʳʿʹʺʵʹʷʼʼʸʸ++;
				continue;
			case '}':
				return ʳʿʹʺʵʹʷʼʼʸʸ + 1;
			}
			Match match = ʼˁˁʼˁʼʹʶʴʾʵ.Match(ʶʸʲʵʽʽʿʴʴʴʴ, ʳʿʹʺʵʹʷʼʼʸʸ);
			if (match.Success)
			{
				uint num2 = uint.Parse(match.Groups["offset"].Value);
				if (num2 < num)
				{
					ʷʴʼʾˁʴʾʶʵʵʷ(this, ʶʸʲʵʽʽʿʴʴʴʴ, ʳʿʹʺʵʹʷʼʼʸʸ, $"The event track event occuring at offset {ʻʴʲʳʴʽʹʸʵʸʼ} is out of order. It comes after the event at {num} which is illegal.");
				}
				num = num2;
				string value = match.Groups["event"].Value;
				if (value.StartsWith("section "))
				{
					string text = value.Substring("section ".Length);
					ʼʺʾʼˁʼʹˁˁʷʻ(new ʸʻʲʵˁˁʻʷʳʴʶ(text.Replace('_', ' '), num2));
				}
				else if (value.StartsWith("phrase_start"))
				{
					ʿʸʾʾʺʸʶʲʴʷʵ.Add(new ʽʵʳʻʴʸʿʹʳʼʵ(ʽʵʳʻʴʸʿʹʳʼʵ.ʽʽʳʾʿˀʹʿʻʷʾ.PhraseStart, num2, string.Empty));
				}
				else if (value.StartsWith("phrase_end"))
				{
					ʿʸʾʾʺʸʶʲʴʷʵ.Add(new ʽʵʳʻʴʸʿʹʳʼʵ(ʽʵʳʻʴʸʿʹʳʼʵ.ʽʽʳʾʿˀʹʿʻʷʾ.PhraseEnd, num2, string.Empty));
				}
				else if (value.StartsWith("lyric "))
				{
					string ʻʲʽʹʹʶˀʵʸʺʿ = value.Substring("lyric ".Length);
					ʿʸʾʾʺʸʶʲʴʷʵ.Add(new ʽʵʳʻʴʸʿʹʳʼʵ(ʽʵʳʻʴʸʿʹʳʼʵ.ʽʽʳʾʿˀʹʿʻʷʾ.LyricText, num2, ʻʲʽʹʹʶˀʵʸʺʿ));
				}
				else if (value == "end")
				{
					ˁʶʲʾʹʻʿʾˁʾʾ(num2);
				}
				else if (value == "coda")
				{
					ʾʹʷˀʼʼˁʽʼʽʾ = new ʻˀˁʸʾʲʹʲʶʸʴ(num2, "coda");
				}
				ʳʿʹʺʵʹʷʼʼʸʸ += match.Length;
				continue;
			}
			ʵʺʸʽʺʵʶʷʷˁʵ(this, ʶʸʲʵʽʽʿʴʴʴʴ, ʳʿʹʺʵʹʷʼʼʸʸ);
			return 0;
		}
	}

// ---- K5 the coda record: a tick and a name : ʻˀˁʸʾʲʹʲʶʸʴ.cs lines 1 to 10 of the ilspycmd output ----
public class ʻˀˁʸʾʲʹʲʶʸʴ : ʺʸʸʽʿʾʶʽʻʹʵ
{
	public string ʿʾʷʸʴʾʾʻʵʵʲ;

	public ʻˀˁʸʾʲʹʲʶʸʴ(uint ʳʿʹʺʵʹʷʼʼʸʸ, string ʿʾʷʸʴʾʾʻʵʵʲ)
		: base(ʳʿʹʺʵʹʷʼʼʸʸ)
	{
		this.ʿʾʷʸʴʾʾʻʵʵʲ = ʿʾʷʸʴʾʾʻʵʵʲ;
	}
}

// ---- K6 the ending object: lane word 32768, start second, end second, start tick, length in ticks : ʾʹʷˀʼʼˁʽʼʽʾ.cs lines 1 to 14 of the ilspycmd output ----
public class ʾʹʷˀʼʼˁʽʼʽʾ : ʶʼˀˁʲʴʿʾʵʲʻ
{
	public const ushort ʴʾʸʺʺʻˀˀʹʷʴ = 32768;

	public float ʲʸʺʺʼʷʵʵʶʵˁ { get; set; }

	public float ʻʾʺʸʾʹʿʳʴʸʽ { get; set; }

	public ushort ʿˀʸʻʺʸʳʺʴʻʿ => 32768;

	public uint ʵʿʵʲʽʽʽʵʸˀʾ { get; set; }

	public int ʷʳʽʵʳʴʼʲʴˁʲ { get; set; }
}

// ---- K7 the play data the builder returns holds the ending : ʶˀʵˁʹʿˀʶʿʲʾ.cs lines 8 to 19 of the ilspycmd output ----
public static class ʶˀʵˁʹʿˀʶʿʲʾ
{
	public struct ʹʲʼʺʶʷʾʶʿʺʹ
	{
		public List<ʼˀˀʸʸʶʳʼʳʸʶ> ˀʶʵʾʻʹʲʿˀʻˀ;

		public List<ʴˁʵʽʽʷʺʻʴˀʸ> ʴʷʼˁʲʸʲʽʽʼʿ;

		public List<ʲʺʲʴʶʴʶʻʺʷʴ> ʲʻʳʸʵʲˀʿʺʴʼ;

		public ʾʹʷˀʼʼˁʽʼʽʾ ʵʿʶʶˁʷˁˀʳʲʲ;
	}

// ---- K7 the end of the builder: the ending is built and stored on the play data : ʶˀʵˁʹʿˀʶʿʲʾ.cs lines 928 to 937 of the ilspycmd output ----
		List<ʼʽʳʵʴʷʾʼʽˁʷ> list = ˀʺʷʺʵʾʼʿʹʼʸ2.ʳʿʴʵʴʾˀʸʳʶʶ;
		ʷʻʺʽʻˀʾʸʹʸʲ = (list.Count > 0) & ʷʻʺʽʻˀʾʸʹʸʲ;
		if (ʷʻʺʽʻˀʾʸʹʸʲ)
		{
			ʸʹʵˁʵʼʾʸʾˀʺ(result.ˀʶʵʾʻʹʲʿˀʻˀ, list);
		}
		ʷʴʹʷʷʶˁʷʷʿʸ(result.ˀʶʵʾʻʹʲʿˀʻˀ, ˀʺʷʺʵʾʼʿʹʼʸ2);
		result.ʵʿʶʶˁʷˁˀʳʲʲ = ʻʶʹʽʾʲʳʸʳʼˀ(result.ˀʶʵʾʻʹʲʿˀʻˀ, ʴʼʿʼʺʹʸʲʽʾʽ, ˀʺʷʺʵʾʼʿʹʼʸ2);
		return result;
	}

// ---- K7 the ending builder: only the written fill whose start tick equals the coda tick : ʶˀʵˁʹʿˀʶʿʲʾ.cs lines 939 to 959 of the ilspycmd output ----
	public static ʾʹʷˀʼʼˁʽʼʽʾ ʻʶʹʽʾʲʳʸʳʼˀ(List<ʼˀˀʸʸʶʳʼʳʸʶ> ʲʿʺʾʻʵˁʽʻʴʸ, ʷʽʻʻʿʵˀˁʽʳʶ ʴʼʿʼʺʹʸʲʽʾʽ, ˀʺʷʺʵʾʼʿʹʼʸ ʴˁʶʳʳʹʽʴʳʽʵ)
	{
		if (ʴʼʿʼʺʹʸʲʽʾʽ.ʾʹʷˀʼʼˁʽʼʽʾ != null)
		{
			foreach (ʳʹʺˁʲʵʳˀʸʿʶ item in ʴˁʶʳʳʹʽʴʳʽʵ.ʸʶʳʸʸʲʶʺʼʽʳ)
			{
				if (ʴʼʿʼʺʹʸʲʽʾʽ.ʾʹʷˀʼʼˁʽʼʽʾ.ʳʿʹʺʵʹʷʼʼʸʸ == item.ʳʿʹʺʵʹʷʼʼʸʸ)
				{
					uint ʼˀʾʲʺˀʾʾʷʹʹ = item.ʳʿʹʺʵʹʷʼʼʸʸ + item.ʽʹʸʲˁʴʸˀʳʻʼ;
					return new ʾʹʷˀʼʼˁʽʼʽʾ
					{
						ʲʸʺʺʼʷʵʵʶʵˁ = item.ʲʸʺʺʼʷʵʵʶʵˁ,
						ʻʾʺʸʾʹʿʳʴʸʽ = ʴˁʶʳʳʹʽʴʳʽʵ.ʷʳʷʻʸʽʽʾˁʽʵ.ʸʳʾʸʼʹʽʾʿʸʵ(item.ʳʿʹʺʵʹʷʼʼʸʸ, ʼˀʾʲʺˀʾʾʷʹʹ),
						ʵʿʵʲʽʽʽʵʸˀʾ = item.ʳʿʹʺʵʹʷʼʼʸʸ,
						ʷʳʽʵʳʴʼʲʴˁʲ = (int)item.ʽʹʸʲˁʴʸˀʳʻʼ
					};
				}
			}
		}
		return null;
	}

// ---- K8 BasePlayer: the ending and the two in-window bools : BasePlayer.cs lines 212 to 216 of the ilspycmd output ----
	public ʾʹʷˀʼʼˁʽʼʽʾ ʵʿʶʶˁʷˁˀʳʲʲ;

	protected bool ʳˁʽʿʴʲʼʿʼˁʼ;

	protected bool ʸʳʵʵˁʴʺʿʺʼʳ;

// ---- K8 BasePlayer.Update, its head : BasePlayer.cs lines 292 to 293 of the ilspycmd output ----
	protected virtual void Update()
	{

// ---- K8 BasePlayer.Update: last frame's value is kept, then the bool is set while the chart tick is in [start tick, start tick + length) : BasePlayer.cs lines 332 to 344 of the ilspycmd output ----
		if (ʵʿʶʶˁʷˁˀʳʲʲ != null)
		{
			ʸʳʵʵˁʴʺʿʺʼʳ = ʳˁʽʿʴʲʼʿʼˁʼ;
			long num = ʵʿʶʶˁʷˁˀʳʲʲ.ʵʿʵʲʽʽʽʵʸˀʾ + ʵʿʶʶˁʷˁˀʳʲʲ.ʷʳʽʵʳʴʼʲʴˁʲ;
			if (ˀʹʳʴʸʺʳʴʷʵʽ.ʺʼʲʾʷˀʽʷʲʹʿ >= ʵʿʶʶˁʷˁˀʳʲʲ.ʵʿʵʲʽʽʽʵʸˀʾ && ˀʹʳʴʸʺʳʴʷʵʽ.ʺʼʲʾʷˀʽʷʲʹʿ < num)
			{
				ʳˁʽʿʴʲʼʿʼˁʼ = true;
			}
			else
			{
				ʳˁʽʿʴʲʼʿʼˁʼ = false;
			}
		}

// ---- K8 BasePlayer at load: the play data's ending is copied onto the player : BasePlayer.cs lines 515 to 523 of the ilspycmd output ----
		{
			ʶˀʵˁʹʿˀʶʿʲʾ.ʹʲʼʺʶʷʾʶʿʺʹ ʹʲʼʺʶʷʾʶʿʺʹ = ʶˀʵˁʹʿˀʶʿʲʾ.ʹʹʾʴʳʶʼʵʳʼʼ(this, ˀʹʳʴʸʺʳʴʷʵʽ.ʴʼʿʼʺʹʸʲʽʾʽ);
			ˀʶʵʾʻʹʲʿˀʻˀ = ʹʲʼʺʶʷʾʶʿʺʹ.ˀʶʵʾʻʹʲʿˀʻˀ;
			ʻʵˁʼˁʺʻʽʻʽʲ = ʹʲʼʺʶʷʾʶʿʺʹ;
			ˁʲʷʹˀʸʷʽʽʷʳ();
			ʲʻʳʸʵʲˀʿʺʴʼ = ʹʲʼʺʶʷʾʶʿʺʹ.ʲʻʳʸʵʲˀʿʺʴʼ;
			ʴʷʼˁʲʸʲʽʽʼʿ = ʹʲʼʺʶʷʾʶʿʺʹ.ʴʷʼˁʲʸʲʽʽʼʿ;
			ʵʿʶʶˁʷˁˀʳʲʲ = ʹʲʼʺʶʷʾʶʿʺʹ.ʵʿʶʶˁʷˁˀʳʲʲ;
		}

// ---- K9 DrumsPlayer miss handler (the name 1.1 gives its drums miss override): its audio call is skipped while the bool is set : DrumsPlayer.cs lines 154 to 189 of the ilspycmd output ----
	public override void ʳʶˀˁʶʶʽʽʷʼʼ(ʼˀˀʸʸʶʳʼʳʸʶ ʻʳˁʿʴʳʳʳʶˁʲ)
	{
		if (base.ʿˀʺʶʷˀʲʾʼʺʲ && ʻʳˁʿʴʳʳʳʶˁʲ.ˁʾʹʾʹʸʸʳʷʹʹ)
		{
			ʾʼʺʻˀʵʶʸʶʻʳ(ʻʳˁʿʴʳʳʳʶˁʲ);
			return;
		}
		if ((ʻʳˁʿʴʳʳʳʶˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ & ʼʶʻʻʵʷʽˁˁˁʺ) != 0 && ʼˁʼʶʻʲʷʽʷʻʳ < (uint)(ʸʾʸʲʽʷʽʽʵʵʳ ? 4 : 2))
		{
			ʼˁʼʶʻʲʷʽʷʻʳ++;
			ʾʼʺʻˀʵʶʸʶʻʳ(ʻʳˁʿʴʳʳʳʶˁʲ);
			return;
		}
		if ((ʻʳˁʿʴʳʳʳʶˁʲ.ˀʷˁʵʹʳʿʵʼʹˀ & ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.DRUMS_LANE_DOUBLE) != ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.NONE && ʼʶʻʻʵʷʽˁˁˁʺ != 0 && (ʼʶʻʻʵʷʽˁˁˁʺ & ʻʳˁʿʴʳʳʳʶˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ) == 0)
		{
			ʼʶʵˀʳʳʾʳʹʺʹ(ʻʳˁʿʴʳʳʳʶˁʲ);
			ʼˁʼʶʻʲʷʽʷʻʳ++;
			ʾʼʺʻˀʵʶʸʶʻʳ(ʻʳˁʿʴʳʳʳʶˁʲ);
			return;
		}
		if ((ʻʳˁʿʴʳʳʳʶˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ & ʼʶʻʻʵʷʽˁˁˁʺ) != 0 && ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ - ʺʲʷʻʵʸʶʼʽʺʼ < 0.075)
		{
			ʾʼʺʻˀʵʶʸʶʻʳ(ʻʳˁʿʴʳʳʳʶˁʲ);
			return;
		}
		if ((ʻʳˁʿʴʳʳʳʶˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ & 0x180) == 0)
		{
			ʷʷʵʻʹʻʼʻʺʾʼ();
		}
		base.ʳʶˀˁʶʶʽʽʷʼʼ(ʻʳˁʿʴʳʳʳʶˁʲ);
		int ʸʴʶʾˀʳʵʹʴʻʼ = BassAudioManager.ʲʳˀʼˀʲʵʸʳʴʹ(ʶʼʽʳʶʳʽʹʿʺʶ, ʻʳˁʿʴʳʳʳʶˁʲ.ʿʳʼʽʽˁʾʾʲʴʽ, ʻʳˁʿʴʳʳʳʶˁʲ.ʽʺˀʺʼʺʶʴʿʳʷ, ʻʳˁʿʴʳʳʳʶˁʲ.ʿˀʸʻʺʸʳʺʴʻʿ == 128, ʻʳˁʿʴʳʳʳʶˁʲ.ʿʳʽʿʻʶʸʵʲʼʷ);
		if (!ʳˁʽʿʴʲʼʿʼˁʼ)
		{
			BassAudioManager.ʷʲʺʷʻʳʾʶˁˀʷ.ʷʵʸʳʿˀˀʵʷʹˁ(ʸʴʶʾˀʳʵʹʴʻʼ, ʾʷʾˀʶʼʸʴˁʻʴ: false);
		}
	}

// ---- K9 DrumsPlayer press handler, its head : DrumsPlayer.cs lines 291 to 292 of the ilspycmd output ----
	private void ʿʶʲʳʲʴʴʵʴʲʷ()
	{

// ---- K9 the press handler hands its leftover pad bits to a leftover method : DrumsPlayer.cs lines 359 to 359 of the ilspycmd output ----
			ʾˁʻʽʺʷʵʹʹʽʺ((ushort)(ʴʼˀʴʳʺʾˀˁʳʶ ^ num));

// ---- K9 the press handler hands its leftover pad bits to the other leftover method : DrumsPlayer.cs lines 436 to 436 of the ilspycmd output ----
			ʴʻˁʵʾʽʾʶʷʾʽ((ushort)(ʴʼˀʴʳʺʾˀˁʳʶ ^ num));

// ---- K9 DrumsPlayer hit handler: its audio call is skipped while the bool is set : DrumsPlayer.cs lines 659 to 709 of the ilspycmd output ----
	protected override void ʾʼʺʻˀʵʶʸʶʻʳ(ʼˀˀʸʸʶʳʼʳʸʶ ʼʽʶʽʴʳˀˁˁʼʸ)
	{
		if ((ʼʽʶʽʴʳˀˁˁʼʸ.ʿˀʸʻʺʸʳʺʴʻʿ & 0x180) == 0 && ʼʶʻʻʵʷʽˁˁˁʺ != 0 && (ʼʽʶʽʴʳˀˁˁʼʸ.ˀʷˁʵʹʳʿʵʼʹˀ & (ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.DRUMS_LANE | ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.DRUMS_LANE_DOUBLE)) == 0)
		{
			ʻʺʳˁʷʿʾʶʿʸʲ++;
			if (ʻʺʳˁʷʿʾʶʿʸʲ >= 3)
			{
				ʷʷʵʻʹʻʼʻʺʾʼ();
			}
		}
		if ((ʼʽʶʽʴʳˀˁˁʼʸ.ˀʷˁʵʹʳʿʵʼʹˀ & ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.DRUMS_LANE_END) != ʼˀˀʸʸʶʳʼʳʸʶ.ʴʴʶʹʼʳʽʵʴʳʿ.NONE)
		{
			ʺʲʽˀʹʲʷʷʺˁʾ = true;
			ʽˁʳʳʲʸʼʶʾʺʸ = ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ;
		}
		int num = ʴʹʷʵʹʴʷʳʾʼʿ(ʼʽʶʽʴʳˀˁˁʼʸ);
		if (ʼʽʶʽʴʳˀˁˁʼʸ.ʽʾʼʸʼʲʴʴʺʿʶ)
		{
			if (num < ˁʺʺʷʻʼʷʾʽʴʼ && num >= 0)
			{
				ʼʽʶʽʴʳˀˁˁʼʸ.ʹʸˀʻʵʹʼʿʽʽʺ = true;
				ʲˀʵʻʿʴʹʵʿʼʻ++;
			}
			else if (ʵˁʺʹʶʷʹʼʷʽʴ)
			{
				return;
			}
		}
		else if (ʼʽʶʽʴʳˀˁˁʼʸ.ʿʾʵʳˁˁʲʿʵʻʴ)
		{
			if (num >= ˁʺʺʷʻʼʷʾʽʴʼ && num >= 0)
			{
				ʼʽʶʽʴʳˀˁˁʼʸ.ʹʸˀʻʵʹʼʿʽʽʺ = true;
				ʴˁʿʷʹˀˀʲˀʹˀ++;
			}
			else if (ʵˁʺʹʶʷʹʼʷʽʴ)
			{
				return;
			}
		}
		ʼʽʶʽʴʳˀˁˁʼʸ.ʿʿʷʾʹʼʸʷˀʼʴ = true;
		ʹˀʽʿʽʹʲʶʺʳʶ = false;
		base.ʾʼʺʻˀʵʶʸʶʻʳ(ʼʽʶʽʴʳˀˁˁʼʸ);
		ʻʴʵʹʷʵˁˀʶˁʽ(ʼʽʶʽʴʳˀˁˁʼʸ);
		ʳʿʳʸˀʵʴʴʵʹʲ(ʼʽʶʽʴʳˀˁˁʼʸ);
		int ʸʴʶʾˀʳʵʹʴʻʼ = BassAudioManager.ʲʳˀʼˀʲʵʸʳʴʹ(ʶʼʽʳʶʳʽʹʿʺʶ, ʼʽʶʽʴʳˀˁˁʼʸ.ʿʳʼʽʽˁʾʾʲʴʽ, ʼʽʶʽʴʳˀˁˁʼʸ.ʽʺˀʺʼʺʶʴʿʳʷ, ʼʽʶʽʴʳˀˁˁʼʸ.ʿˀʸʻʺʸʳʺʴʻʿ == 128, ʼʽʶʽʴʳˀˁˁʼʸ.ʿʳʽʿʻʶʸʵʲʼʷ);
		if (!ʳˁʽʿʴʲʼʿʼˁʼ)
		{
			BassAudioManager.ʷʲʺʷʻʳʾʶˁˀʷ.ʷʵʸʳʿˀˀʵʷʹˁ(ʸʴʶʾˀʳʵʹʴʻʼ, ʾʷʾˀʶʼʸʴˁʻʴ: true);
		}
	}

// ---- K9 a second caller of the first leftover method : DrumsPlayer.cs lines 790 to 790 of the ilspycmd output ----
			ʴʻˁʵʾʽʾʶʷʾʽ((ushort)(ʴʼˀʴʳʺʾˀˁʳʶ ^ num));

// ---- K9 the first leftover method: its whole body runs only while the bool is clear : DrumsPlayer.cs lines 810 to 831 of the ilspycmd output ----
	private void ʴʻˁʵʾʽʾʶʷʾʽ(ushort ˀʹʲʶʿʶʾˀʸʹʺ)
	{
		if (!ʳˁʽʿʴʲʼʿʼˁʼ)
		{
			if ((ˀʹʲʶʿʶʾˀʸʹʺ & ʼʶʻʻʵʷʽˁˁˁʺ) == ˀʹʲʶʿʶʾˀʸʹʺ)
			{
				ʹˁʻʺʿʶʿʼʲʴʵ(ˀʹʲʶʿʶʾˀʸʹʺ);
				ʼˁʼʶʻʲʷʽʷʻʳ = 1u;
			}
			else if (ʼʶʻʻʵʷʽˁˁˁʺ != 0 && ʸʾʸʲʽʷʽʽʵʵʳ && !ʽˀʻʼʶʽʸˀʾʽʴ && (ˀʹʲʶʿʶʾˀʸʹʺ & -56) != 0)
			{
				ʽˀʻʼʶʽʸˀʾʽʴ = true;
				ʼˁʼʶʻʲʷʽʷʻʳ = 0u;
			}
			else if (!ʻˀʺʺʹʳʻʵˀʶʳ || (ʴʼˀʴʳʺʾˀˁʳʶ & 1) != 0 || (ʴʼˀʴʳʺʾˀˁʳʶ & -46) != -37 || ˀʹʲʶʿʶʾˀʸʹʺ == 0 || (ˀʹʲʶʿʶʾˀʸʹʺ & ʼʵʺʺʻʷˁʳʼˁʷ) == 0)
			{
				ʹʽʾʷʷʴʶʴˀʷʾ();
				ʶʹʼˀʶʾʴʺʼʻˁ(ʸʿʺʶʽʷʸʽʻʳʺ: true);
				ʷʸʽˀʾʻʹʷʺˀʽ++;
			}
		}
	}

// ---- K9 DrumsPlayer.Update: the Drums stem call while the bool is set and on the frame after, then the three-way poll route : DrumsPlayer.cs lines 916 to 948 of the ilspycmd output ----
	protected override void Update()
	{
		base.Update();
		if (ʺʴʺʹʷʴʿʺˁʷʼ && ʴʺʴʿʶʹʵʺˀʽʻ.ʵˁʷʺʹʼˁʸʾʶʷ && !ʿʷʺʶʼˁʵʺˀʿˁ)
		{
			ʿʷʺʶʼˁʵʺˀʿˁ = true;
		}
		else if (ʿʷʺʶʼˁʵʺˀʿˁ && ʹʿʷʾʹʵʴʹʶʹʶ != 0)
		{
			ʿʷʺʶʼˁʵʺˀʿˁ = false;
		}
		if (ʳˁʽʿʴʲʼʿʼˁʼ)
		{
			BassAudioManager.ʷʲʺʷʻʳʾʶˁˀʷ.ˁʺʳʴʷʳʴʵʽˁʿ(ʷʽʻʻʿʵˀˁʽʳʶ.ʼˀʼʳʴˁʳʾʲˁʾ.Drums, ʾʷʾˀʶʼʸʴˁʻʴ: false, 0.15f);
		}
		else if (ʸʳʵʵˁʴʺʿʺʼʳ)
		{
			BassAudioManager.ʷʲʺʷʻʳʾʶˁˀʷ.ˁʺʳʴʷʳʴʵʽˁʿ(ʷʽʻʻʿʵˀˁʽʳʶ.ʼˀʼʳʴˁʳʾʲˁʾ.Drums, ʾʷʾˀʶʼʸʴˁʻʴ: true);
		}
		if (ʴʺʴʿʶʹʵʺˀʽʻ.ʵˁʷʺʹʼˁʸʾʶʷ || ʿʷʺʶʼˁʵʺˀʿˁ || (ʹʿʷʾʹʵʴʹʶʹʶ == 0 && !ˀʲʲʺʵʹʽʶʽʶʹ))
		{
			ʻʺʵʹʼʷʿʶˀʸʿ();
		}
		else if (ʳˁʽʿʴʲʼʿʼˁʼ)
		{
			ʻʺʵʹʼʷʿʶˀʸʿ();
			ʿʶʲʳʲʴʴʵʴʲʷ();
		}
		else
		{
			ʿʶʲʳʲʴʴʵʴʲʷ();
		}
	}

// ---- K9 the second leftover method (the name 1.1 gives its overhit method): its whole body runs only while the bool is clear : DrumsPlayer.cs lines 1047 to 1068 of the ilspycmd output ----
	private void ʾˁʻʽʺʷʵʹʹʽʺ(ushort ˀʹʲʶʿʶʾˀʸʹʺ)
	{
		if (!ʳˁʽʿʴʲʼʿʼˁʼ)
		{
			if ((ˀʹʲʶʿʶʾˀʸʹʺ & ʼʶʻʻʵʷʽˁˁˁʺ) == ˀʹʲʶʿʶʾˀʸʹʺ)
			{
				ʸʶʳʿʿʻˀʼʼʻʻ(ˀʹʲʶʿʶʾˀʸʹʺ);
				ʼˁʼʶʻʲʷʽʷʻʳ = 0u;
			}
			else if (ʼʶʻʻʵʷʽˁˁˁʺ != 0 && ʸʾʸʲʽʷʽʽʵʵʳ && !ʽˀʻʼʶʽʸˀʾʽʴ && (ˀʹʲʶʿʶʾˀʸʹʺ & 0x180) != 0)
			{
				ʽˀʻʼʶʽʸˀʾʽʴ = true;
				ʼˁʼʶʻʲʷʽʷʻʳ = 0u;
			}
			else if (!ʻˀʺʺʹʳʻʵˀʶʳ || (ʴʼˀʴʳʺʾˀˁʳʶ & 1) != 1 || (ʴʼˀʴʳʺʾˀˁʳʶ & 0x40) != 64 || ˀʹʲʶʿʶʾˀʸʹʺ == 0 || (ˀʹʲʶʿʶʾˀʸʹʺ & ʼʵʺʺʻʷˁʳʼˁʷ) == 0)
			{
				ʷʷʵʻʹʻʼʻʺʾʼ();
				ʶʹʼˀʶʾʴʺʼʻˁ(ʸʿʺʶʽʷʸʽʻʳʺ: true);
				ʷʸʽˀʾʻʹʷʺˀʽ++;
			}
		}
	}

// ---- K10 DrumsNoteRenderer: the ending draw list : DrumsNoteRenderer.cs lines 22 to 22 of the ilspycmd output ----
	protected List<ʾʹʷˀʼʼˁʽʼʽʾ> ˁʳʴʳʳʾʺʾˀʾʴ = new List<ʾʹʷˀʼʼˁʽʼʽʾ>();

// ---- K10 DrumsNoteRenderer: lane word to column; 32768 shares column 4 with 128 : DrumsNoteRenderer.cs lines 139 to 163 of the ilspycmd output ----
	protected override int ˁʷˀʷʹʲʲʿʼˀʿ(ushort ʶʻʼʴʼʻʼʽʼʿʻ)
	{
		if (ʽʺʸʼʿʹˁˀʼʴʾ)
		{
			return ˁʸʷʻʼʵʴʵˁʴʿ(ʶʻʼʴʼʻʼʽʼʿʻ);
		}
		switch (ʶʻʼʴʼʻʼʽʼʿʻ)
		{
		case 1:
			return 0;
		case 2:
		case 16:
			return 1;
		case 4:
		case 32:
			return 2;
		case 8:
		case 64:
			return 3;
		case 128:
		case 32768:
			return 4;
		default:
			return -1;
		}

// ---- K10 DrumsNoteRenderer: the other lane word to column map; 32768 again shares column 4 with 128 : DrumsNoteRenderer.cs lines 847 to 868 of the ilspycmd output ----
	protected int ˁʸʷʻʼʵʴʵˁʴʿ(ushort ʶʻʼʴʼʻʼʽʼʿʻ)
	{
		switch (ʶʻʼʴʼʻʼʽʼʿʻ)
		{
		case 1:
			return 3;
		case 2:
		case 16:
			return 2;
		case 4:
		case 32:
			return 1;
		case 8:
		case 64:
			return 0;
		case 128:
		case 32768:
			return 4;
		default:
			return -1;
		}
	}

// ---- K10 DrumsNoteRenderer.Update: the ending is added to its draw list once : DrumsNoteRenderer.cs lines 870 to 879 of the ilspycmd output ----
	protected override void Update()
	{
		if (ʵˀʻʳʿʼʸʳʷʹʸ.ˀʶʵʾʻʹʲʿˀʻˀ == null)
		{
			return;
		}
		if (ʵˀʻʳʿʼʸʳʷʹʸ.ʵʿʶʶˁʷˁˀʳʲʲ != null && ˁʳʴʳʳʾʺʾˀʾʴ.Count == 0)
		{
			ˁʳʴʳʳʾʺʾˀʾʴ.Add(ʵˀʻʳʿʼʸʳʷʹʸ.ʵʿʶʶˁʷˁˀʳʲʲ);
		}

// ---- K10 DrumsNoteRenderer.Update: the draw list is handed to the draw method : DrumsNoteRenderer.cs lines 930 to 933 of the ilspycmd output ----
		if (ˁʳʴʳʳʾʺʾˀʾʴ.Count > 0)
		{
			num4 = ʹʴʶʽʶʹʿʷˀʳʾ(ˁʳʴʳʳʾʺʾˀʾʴ, ʺʳʴʹʶˁʴʷʿʴʻ, ʸʽʹʵʸʵʺʶʷʶʷ, 0, 1, num4);
		}
