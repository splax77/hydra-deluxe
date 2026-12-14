	private void ʵʶʴʷʲʼʷʿʵʿʴ(StreamReader ˁʾʼʳʳʾʻʾʽʲˁ)
	{
		try
		{
			string text = ˁʾʼʳʳʾʻʾʽʲˁ.ReadToEnd();
			string text2 = null;
			int num = -1;
			int num2 = -1;
			int num3 = 0;
			if (num3 < text.Length)
			{
				while (num3 < text.Length)
				{
					switch (text[num3])
					{
					case '\t':
					case '\n':
					case '\r':
					case ' ':
						num3++;
						break;
					case '[':
						num3++;
						num = num3;
						num2 = 0;
						while (text[num3] != ']')
						{
							num3++;
							num2++;
						}
						text2 = text.Substring(num, num2);
						num3++;
						while (true)
						{
							switch (text[num3])
							{
							case '\t':
							case '\n':
							case '\r':
							case ' ':
								goto IL_00dc;
							case '{':
								break;
							default:
								ʽʻˀʺʳʲʴʳʶʿʵ(this, text, num3);
								return;
							}
							break;
							IL_00dc:
							num3++;
						}
						num3++;
						while (true)
						{
							switch (text[num3])
							{
							case '\t':
							case '\n':
							case '\r':
							case ' ':
								goto IL_0127;
							}
							break;
							IL_0127:
							num3++;
						}
						num3 = ʴʺʵʽʳʽʶʺʵʸʽ(text2, text, num3);
						break;
					default:
						ʽʻˀʺʳʲʴʳʶʿʵ(this, text, num3);
						return;
					}
				}
			}
			ʽʳʶʲʾʵʴʻʽʻʺ();
		}
		catch (Exception exception)
		{
			Debug.LogException(exception);
			ʿʹʶʲʳˁˁʹʼʻʸ = false;
		}
		finally
		{
		}
	}

	public ʷʽʻʻʿʵˀˁʽʳʶ ʿʲʷʹʿʳʾʳʷˀʾ(bool ʻˀʽʿʼʹʳʼʵˁˁ)
	{
		isTypeCached = false;
		if (isEnc)
		{
			if (isMIDIChart)
			{
				return ʻˀʵˁʺʷʳˀʷʻʳ.ʻʵˀʸʲʶˀˁʲʵˁ(songEnc.ʶˁʾʲʹʳʸʻʽʶʺ, ʻˀʽʿʼʹʳʼʵˁˁ);
			}
			return new ʷʽʻʻʿʵˀˁʽʳʶ(songEnc.ʶˁʾʲʹʳʸʻʽʶʺ);
		}
		if (isMIDIChart)
		{
			return ʻˀʵˁʺʷʳˀʷʻʳ.ʻʵˀʸʲʶˀˁʲʵˁ(folderPath, ʻˀʽʿʼʹʳʼʵˁˁ);
		}
		return new ʷʽʻʻʿʵˀˁʽʳʶ(folderPath);
	}

	private bool ʴʽʸˁʺʺʻˀʳˀʸ(SongEntry ʺʴʸʺˁʷʿʽʵʾʺ)
	{
		ʷʽʻʻʿʵˀˁʽʳʶ ʷʽʻʻʿʵˀˁʽʳʶ2 = ʺʴʸʺˁʷʿʽʵʾʺ.ʿʲʷʹʿʳʾʳʷˀʾ(ʻˀʽʿʼʹʳʼʵˁˁ: true);
		if (ʷʽʻʻʿʵˀˁʽʳʶ2 == null || !ʷʽʻʻʿʵˀˁʽʳʶ2.ʿʹʶʲʳˁˁʹʼʻʸ)
		{
			ʼʵʴʸʷʵʻʲʶʸʹ.Add(ʺʴʸʺˁʷʿʽʵʾʺ.folderPath);
			ˁʴʻʹʵʶʲʺʸˁʾ.ˁʻʳʺʻˀʴʻʻʴʶ(ʺʴʸʺˁʷʿʽʵʾʺ.iniPath);
			ˁʴʻʹʵʶʲʺʸˁʾ.ˁʻʳʺʻˀʴʻʻʴʶ(ʺʴʸʺˁʷʿʽʵʾʺ.chartPath);
			return false;
		}

			if (ʼʵʴʸʷʵʻʲʶʸʹ.Count > 0)
			{
				streamWriter.WriteLine("ERROR: These folders have corrupt (or broken) notes.mid or notes.chart files!");

		foreach (string item in ʸʲʳʷˁʲʿʸʺʾʺ)
		{
			ʷʹʼʸʲʷʼʸʴʶʿ++;
			try
			{
				if (item.EndsWith(".sng"))
				{
					SongEntry songEntry = new SongEntry(item);
					if (ʴʽʸˁʺʺʻˀʳˀʸ(songEntry))

							if (num2 > 0 && ʴʽʸˁʺʺʻˀʳˀʸ(songEntry2))

			catch (Exception ex)
			{
				string arg = ((ʸʲʳʷˁʲʿʸʺʾʺ == null) ? "<NULL PATH>" : ((ʷʹʼʸʲʷʼʸʴʶʿ <= ʸʲʳʷˁʲʿʸʺʾʺ.Count) ? item : "<OOB PATH>"));
				string ʻʳʲʲʳʿʶʹʽʵʼ = $"Encountered exception while attempting to load {arg}";
				ˁˁʽʳʲʻʶʸʾʻˁ.Add(new ʿˁʺʶʹʺʻʶʲʸʼ(ʻʳʲʲʳʿʶʹʽʵʼ, ex));
				Debug.LogException(ex);
			}

	public static ʷʽʻʻʿʵˀˁʽʳʶ ʻʵˀʸʲʶˀˁʲʵˁ(string ʵʿʴˁʾʷˀʹˁʸʼ, bool ʲʻʵʵˀˁʸʺʷˀʹ)
	{
		byte[] data = ˁʴʻʹʵʶʲʺʸˁʾ.ˁʹʷʼʴʿʶʴʹʽʽ(Path.Combine(ʵʿʴˁʾʷˀʹˁʸʼ, "notes.mid"));
		MidiFile ʺʷʸʼʲˁʿʿˀʾʹ;
		try
		{
			ʺʷʸʼʲˁʿʿˀʾʹ = MidiFile.Read(data);
		}
		catch (SystemException exception)
		{
			Debug.LogException(exception);
			return null;
		}
		return ʸʳʺʽʸˀʲʴʸʾˁ(ʺʷʸʼʲˁʿʿˀʾʹ, ʲʻʵʵˀˁʸʺʷˀʹ);
	}
