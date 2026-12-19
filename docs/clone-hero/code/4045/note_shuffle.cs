	public static ʹʲʼʺʶʷʾʶʿʺʹ ʹʹʾʴʳʶʼʵʳʼʼ(BasePlayer ʾʵʻʳʷʴʼʲʻʶʷ, ʷʽʻʻʿʵˀˁʽʳʶ ʴʼʿʼʺʹʸʲʽʾʽ, bool ʷʻʺʽʻˀʾʸʹʸʲ = true)
	{
		Instrument instrument = ʾʵʻʳʷʴʼʲʻʶʷ.ʾʵʻʳʷʴʼʲʻʶʷ.ʲʼʽʺʿʹʽʻʵʺʶ.instrument;
		StrikeCore.ControllerType getControllerType = ʾʵʻʳʷʴʼʲʻʶʷ.ʾʵʻʳʷʴʼʲʻʶʷ.ʲʼʽʺʿʹʽʻʵʺʶ.controllerType.GetControllerType;
		ʹʺʿʻʲʹʻʹʹʵʸ ʲʼʽʺʿʹʽʻʵʺʶ = ʾʵʻʳʷʴʼʲʻʶʷ.ʾʵʻʳʷʴʼʲʻʶʷ.ʲʼʽʺʿʹʽʻʵʺʶ;
		ʷʽʻʻʿʵˀˁʽʳʶ.ʼˀʼʳʴˁʳʾʲˁʾ ʷʻʺʼʴʶʴʳʽʺʿ = ʲʼʽʺʿʹʽʻʵʺʶ.ʺʽʼʼʴʽʴʾʲʷˁ;
		if (ʲʼʽʺʿʹʽʻʵʺʶ.ʺʽʼʼʴʽʴʾʲʷˁ == ʷʽʻʻʿʵˀˁʽʳʶ.ʼˀʼʳʴˁʳʾʲˁʾ.ProDrums)
		{
			ʷʻʺʼʴʶʴʳʽʺʿ = ʷʽʻʻʿʵˀˁʽʳʶ.ʼˀʼʳʴˁʳʾʲˁʾ.Drums;
		}
		ʹʲʼʺʶʷʾʶʿʺʹ result = default(ʹʲʼʺʶʷʾʶʿʺʹ);
		ˀʺʷʺʵʾʼʿʹʼʸ ˀʺʷʺʵʾʼʿʹʼʸ2 = ʴʼʿʼʺʹʸʲʽʾʽ.ʸˁʸˁˀʸʵʴʶʼʷ(ʷʻʺʼʴʶʴʳʽʺʿ, ʲʼʽʺʿʹʽʻʵʺʶ.ˁʽʺʲʵʼˁʿʶʻʽ);
		result.ˀʶʵʾʻʹʲʿˀʻˀ = ʿʹʿʸʹʽʾʻʸʵʵ(ʴʼʿʼʺʹʸʲʽʾʽ, ˀʺʷʺʵʾʼʿʹʼʸ2, ʲʼʽʺʿʹʽʻʵʺʶ.instrument, getControllerType);
		result.ʴʷʼˁʲʸʲʽʽʼʿ = null;
		result.ʲʻʳʸʵʲˀʿʺʴʼ = null;
		if (result.ˀʶʵʾʻʹʲʿˀʻˀ.Count == 0)
		{
			return result;
		}
		if (ʲʼʽʺʿʹʽʻʵʺʶ.IsDrumsInstrument)
		{
			ʶʺʹʻʽʷʿʷʸʶʽ.ʾʸˁʳʵʸˁʾʽʺʳ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument, GlobalVariables.ʷʲʺʷʻʳʾʶˁˀʷ.ʺʹʽʺʴʴʿʽʸʳˁ.forceFiveLane);
			ʶʺʹʻʽʷʿʷʸʶʽ.ʴʻʷʽʺʹʽʲʲʿʾ(result.ˀʶʵʾʻʹʲʿˀʻˀ, result.ʲʻʳʸʵʲˀʿʺʴʼ);
			result.ʴʷʼˁʲʸʲʽʽʼʿ = ʼʴʲʿʾˁʽʻʹʵʸ(result.ˀʶʵʾʻʹʲʿˀʻˀ, ˀʺʷʺʵʾʼʿʹʼʸ2);
			if (!ʲʼʽʺʿʹʽʻʵʺʶ.HasModifier(Modifier.AllStrums))
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʸʸʶʴʲʳʷʻʿʵʿ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}
			if (getControllerType == StrikeCore.ControllerType.FiveLaneDrums)
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʸʼʴʸʷʺʲʵʻʹʻ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}
			if (instrument != Instrument.ProDrums)
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʿʾʲʽʻʹʺʶˀʹʽ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
				ʶʺʹʻʽʷʿʷʸʶʽ.ʷʽʶʽˁʸʻʵʲʴʶ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}
			else
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʿʳʲʻʴʷʳˀʳʼʷ(result.ˀʶʵʾʻʹʲʿˀʻˀ);
			}
			if (ʲʼʽʺʿʹʽʻʵʺʶ.HasModifier(Modifier.Shuffle))
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʾʿʺʶʼʵʽʽʻʾʹ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}
			if (ʲʼʽʺʿʹʽʻʵʺʶ.HasModifier(Modifier.MirrorMode))
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ˁʽʽʿʺʶʿʷʹʹʲ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}
			if (ʲʼʽʺʿʹʽʻʵʺʶ.HasModifier(Modifier.AllHOPOs))
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʾˀˁʸʷʹʵʶʳʲʼ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}
			if (ʲʼʽʺʿʹʽʻʵʺʶ.HasModifier(Modifier.AllTaps))
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʹˀʵʸʿˁʸʶʴˀʲ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}
			if (ʲʼʽʺʿʹʽʻʵʺʶ.HasModifier(Modifier.AllStrums))
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʸʷʳʼʴʴʳʺʵʻʾ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}
			if (ˀʺʷʺʵʾʼʿʹʼʸ2.ʸʶʳʸʸʲʶʺʼʽʳ.Count == 0)
			{
				result.ʲʻʳʸʵʲˀʿʺʴʼ = ʸˀʽʸʽʳʳʸʼʾʿ(result.ˀʶʵʾʻʹʲʿˀʻˀ, ˀʺʷʺʵʾʼʿʹʼʸ2);
			}
			else
			{
				result.ʲʻʳʸʵʲˀʿʺʴʼ = ʳʷˁʸʵʾʼʷˀʲˁ(result.ˀʶʵʾʻʹʲʿˀʻˀ, ʴʼʿʼʺʹʸʲʽʾʽ, ˀʺʷʺʵʾʼʿʹʼʸ2);
			}
		}
		else
		{
			if (ʲʼʽʺʿʹʽʻʵʺʶ.HasModifier(Modifier.Shuffle))
			{
				ʶʺʹʻʽʷʿʷʸʶʽ.ʾʿʺʶʼʵʽʽʻʾʹ(result.ˀʶʵʾʻʹʲʿˀʻˀ, instrument);
			}

public static class ʶʺʹʻʽʷʿʷʸʶʽ
{
	[StructLayout((LayoutKind)3)]
	[CompilerGenerated]
	private struct ʹʼʼʺˁˁˀʹʼʽʾ
	{
		public int range;
	}

	private static ushort ˁʾʿʲʽʵʽʻʸˀʷ(Instrument ʷʻʺʼʴʶʴʳʽʺʿ)
	{
		switch (ʷʻʺʼʴʶʴʳʽʺʿ)
		{
		case Instrument.GHLGuitar:
		case Instrument.GHLBass:
		case Instrument.GHLRhythm:
		case Instrument.GHLGuitarCoop:
			return 64;
		case Instrument.Guitar:
		case Instrument.Bass:
		case Instrument.Rhythm:
		case Instrument.GuitarCoop:
		case Instrument.Keys:
			return 64;
		case Instrument.Drums:
		case Instrument.ProDrums:
			return 384;
		default:
			return 0;
		}
	}

	[CompilerGenerated]
	internal static ushort ʽʹʷʽʹʲʳʿʹʲʸ(ushort ʶʻʼʴʼʻʼʽʼʿʻ)
	{
		return (ushort)((ʶʻʼʴʼʻʼʽʼʿʻ & 0xF) | ((ʶʻʼʴʼʻʼʽʼʿʻ & 0x70) >> 3));
	}

	public static void ʾʿʺʶʼʵʽʽʻʾʹ(List<ʼˀˀʸʸʶʳʼʳʸʶ> ʲʿʺʾʻʵˁʽʻʴʸ, Instrument ʷʻʺʼʴʶʴʳʽʺʿ)
	{
		int num = 0;
		string checksumString = GlobalVariables.ʷʲʺʷʻʳʾʶˁˀʷ.ʺʹʽʺʴʴʿʽʸʳˁ.checksumString;
		for (int i = 0; i < checksumString.Length; i++)
		{
			num += checksumString[i];
		}
		ushort num2 = 0;
		ushort num3 = 0;
		ushort num4 = 0;
		uint num5 = 0u;
		ushort num6 = 0;
		UnityEngine.Random.InitState(num);
		bool flag = ʷʻʺʼʴʶʴʳʽʺʿ == Instrument.ProDrums || ʷʻʺʼʴʶʴʳʽʺʿ == Instrument.Drums;
		ʹʼʼʺˁˁˀʹʼʽʾ ʹʼʼʺˁˁˀʹʼʽʾ2 = default(ʹʼʼʺˁˁˀʹʼʽʾ);
		ʹʼʼʺˁˁˀʹʼʽʾ2.range = 0;
		switch (ʷʻʺʼʴʶʴʳʽʺʿ)
		{
		case Instrument.GHLGuitar:
		case Instrument.GHLBass:
		case Instrument.GHLRhythm:
		case Instrument.GHLGuitarCoop:
			ʹʼʼʺˁˁˀʹʼʽʾ2.range = 6;
			break;
		case Instrument.Guitar:
		case Instrument.Bass:
		case Instrument.Rhythm:
		case Instrument.GuitarCoop:
		case Instrument.Keys:
			ʹʼʼʺˁˁˀʹʼʽʾ2.range = 5;
			break;
		case Instrument.ProDrums:
			ʹʼʼʺˁˁˀʹʼʽʾ2.range = 7;
			break;
		case Instrument.Drums:
			ʹʼʼʺˁˁˀʹʼʽʾ2.range = 4;
			break;
		}
		ushort num7 = (ushort)((1 << ʹʼʼʺˁˁˀʹʼʽʾ2.range) - 1);
		ushort num8 = ˁʾʿʲʽʵʽʻʸˀʷ(ʷʻʺʼʴʶʴʳʽʺʿ);
		foreach (ʼˀˀʸʸʶʳʼʳʸʶ item in ʲʿʺʾʻʵˁʽʻʴʸ)
		{
			if ((item.ʿˀʸʻʺʸʳʺʴʻʿ & num8) != 0 || (!flag && (item.ʳʷʲʳʻʲˀʼʽʿˁ || item.ʿˀʸʻʺʸʳʺʴʻʿ == num7)))
			{
				continue;
			}
			int ʲʶʵˁʲʺʾʾˀʴʼ = ʵʼʴʿʼʷʷˀʶˁʷ.ˀʴʹˀʾʵʺʶʸʶʽ(item.ʿˀʸʻʺʸʳʺʴʻʿ);
			ushort num9 = 0;
			ushort num10 = (ushort)(item.ʵʹʴʸʽʷʺʳʵʿʳ & 0x7F);
			if (flag && num4 != 0 && num4 == num10)
			{
				int num11 = 0;
				ʵʼʴʿʼʷʷˀʶˁʷ.ˀʿʷʺʶʺʲʴʵʸʹ ˀʿʷʺʶʺʲʴʵʸʹ = ʵʼʴʿʼʷʷˀʶˁʷ.ˁʿʸʲʺʳʴʳˁʼʾ(num10).ʼˀʸʹʴʻʾʶʼʷˁ();
				while (ˀʿʷʺʶʺʲʴʵʸʹ.ʿʵʷʻʵʻʷʵʶʺʼ())
				{
					if (ˀʿʷʺʶʺʲʴʵʸʹ.ʹʺʻʴˀʴʶʲʹʳʿ == item.ʿˀʸʻʺʸʳʺʴʻʿ)
					{
						num9 = ʵʼʴʿʼʷʷˀʶˁʷ.ʾʻʶʷʸˀʿʵˀʶʶ(num2, num11);
						break;
					}
					num11++;
				}
			}
			else
			{
				do
				{
					num9 = ʹʴʳʽˁˁʽʷʲʽʸ(ʲʶʵˁʲʺʾʾˀʴʼ, ref ʹʼʼʺˁˁˀʹʼʽʾ2);
				}
				while ((!flag && num2 == num9) || (flag && ((num9 & ʹʾʷˀˀʾˁʲʲʲʹ(num6)) != 0 || (num9 & ʹʾʷˀˀʾˁʲʲʲʹ(num6)) != 0)));
			}
			if (flag)
			{
				if (num5 == item.ʵʿʵʲʽʽʽʵʸˀʾ)
				{
					num6 |= num9;
				}
				else
				{
					num2 = num6;
					num6 = num9;
					num4 = num3;
					num3 = num10;
				}
			}
			else
			{
				num2 = num9;
			}
			item.ʿˀʸʻʺʸʳʺʴʻʿ = num9;
			num5 = item.ʵʿʵʲʽʽʽʵʸˀʾ;
		}
	}

	[CompilerGenerated]
	internal static ushort ˀʽʹʷʵʿʲʶʾʹʵ(ushort ˀʵʼʼʴˀʹʸʹˀʹ)
	{
		return (ushort)(ˀʵʼʼʴˀʹʸʹˀʹ | ((ˀʵʼʼʴˀʹʸʹˀʹ << 3) & 0x70));
	}

	[CompilerGenerated]
	internal static ushort ʹʴʳʽˁˁʽʷʲʽʸ(int ʲʶʵˁʲʺʾʾˀʴʼ, ref ʹʼʼʺˁˁˀʹʼʽʾ P_1)
	{
		ushort num = 0;
		int num2 = 0;
		while (num2 < ʲʶʵˁʲʺʾʾˀʴʼ)
		{
			int num3 = UnityEngine.Random.Range(0, P_1.range);
			ushort num4 = (ushort)(1 << num3);
			if ((num & num4) == 0)
			{
				num |= num4;
				num2++;
			}
		}
		return num;
	}

	[CompilerGenerated]
	internal static ushort ʹʾʷˀˀʾˁʲʲʲʹ(ushort ʶʻʼʴʼʻʼʽʼʿʻ)
	{
		return ˀʽʹʷʵʿʲʶʾʹʵ(ʽʹʷʽʹʲʳʿʹʲʸ(ʶʻʼʴʼʻʼʽʼʿʻ));
	}

	public struct ˀʿʷʺʶʺʲʴʵʸʹ
	{
		private uint ʶʲʿʼˁʺʹʲʽʾʸ;

		private uint ʾʼˀˀʾʻʾʳʷʻʳ;

		public uint ʹʺʻʴˀʴʶʲʹʳʿ => ʶʲʿʼˁʺʹʲʽʾʸ ^ ʾʼˀˀʾʻʾʳʷʻʳ;

		public bool ʿʵʷʻʵʻʷʵʶʺʼ()
		{
			ʾʼˀˀʾʻʾʳʷʻʳ = ʶʲʿʼˁʺʹʲʽʾʸ;
			ʶʲʿʼˁʺʹʲʽʾʸ &= ʶʲʿʼˁʺʹʲʽʾʸ - 1;
			if (ʶʲʿʼˁʺʹʲʽʾʸ != 0 || ʾʼˀˀʾʻʾʳʷʻʳ != 0)
			{
				return true;
			}
			return false;
		}

	public static ushort ʾʻʶʷʸˀʿʵˀʶʶ(ushort ʶʲʿʼˁʺʹʲʽʾʸ, int ʶʾʸʻʳʴʷʴʶʷʻ)
	{
		int num = 0;
		while (ʶʲʿʼˁʺʹʲʽʾʸ != 0)
		{
			if (num == ʶʾʸʻʳʴʷʴʶʷʻ)
			{
				return (ushort)(ʶʲʿʼˁʺʹʲʽʾʸ & ~(ʶʲʿʼˁʺʹʲʽʾʸ - 1));
			}
			ʶʲʿʼˁʺʹʲʽʾʸ &= (ushort)(ʶʲʿʼˁʺʹʲʽʾʸ - 1);
			num++;
		}
		return 0;
	}

	public static int ˀʴʹˀʾʵʺʶʸʶʽ(ushort ʶʲʿʼˁʺʹʲʽʾʸ)
	{
		int num = 0;
		while (ʶʲʿʼˁʺʹʲʽʾʸ != 0)
		{
			num++;
			ʶʲʿʼˁʺʹʲʽʾʸ &= (ushort)(ʶʲʿʼˁʺʹʲʽʾʸ - 1);
		}
		return num;
	}

	public static ˀʿʷʺʶʺʲʴʵʸʹ ˁʿʸʲʺʳʴʳˁʼʾ(uint ʶʲʿʼˁʺʹʲʽʾʸ)
	{
		return new ˀʿʷʺʶʺʲʴʵʸʹ(ʶʲʿʼˁʺʹʲʽʾʸ);
	}

	public ushort ʵʹʴʸʽʷʺʳʵʿʳ
	{
		get
		{
			ushort num = 0;
			ˀˁˀʼʵʼˀʵʷʸʳ ˀˁˀʼʵʼˀʵʷʸʳ2 = ʾʽʶʻʸʾʳʴʿʳʲ.ʼˀʸʹʴʻʾʶʼʷˁ();
			while (ˀˁˀʼʵʼˀʵʷʸʳ2.ʿʵʷʻʵʻʷʵʶʺʼ())
			{
				ʼˀˀʸʸʶʳʼʳʸʶ ʼˀˀʸʸʶʳʼʳʸʶ2 = ˀˁˀʼʵʼˀʵʷʸʳ2.ʹʺʻʴˀʴʶʲʹʳʿ;
				num |= ʼˀˀʸʸʶʳʼʳʸʶ2.ʿˀʸʻʺʸʳʺʴʻʿ;
			}
			return num;
		}
	}

	[NonSerialized]
	public SongHash checksum;

	private string checksumStringCached;

	public string checksumString
	{
		get
		{
			if (checksumStringCached == null)
			{
				checksumStringCached = checksum.ToString();
			}
			return checksumStringCached;
		}
	}

	public ʷʽʻʻʿʵˀˁʽʳʶ ʿʲʷʹʿʳʾʳʷˀʾ()
	{
		isTypeCached = false;
		byte[] array;
		if (isEnc)
		{
			array = songEnc.ʶˁʾʲʹʳʸʻʽʶʺ;
		}
		else
		{
			SongHash songHash = default(SongHash);
			try
			{
				array = File.ReadAllBytes(chartPath);
				songHash.ComputeHash(array);
			}
			catch (Exception ex)
			{
				Debug.Log("Error loading chart! Exception: " + ex.Message);
				return null;
			}
			if (!songHash.Equals(checksum))
			{
				GlobalVariables.ʷʲʺʷʻʳʾʶˁˀʷ.ʶʵʾˁʹʲʴʷʺˁʺ = true;
				Debug.Log(GlobalVariables.ʷʲʺʷʻʳʾʶˁˀʷ.ʺʹʽʺʴʴʿʽʸʳˁ.Name.ˁʴʿˁʾʹʶʷʵʷʵ + " needs to be rescanned!");
				return null;
			}
		}
