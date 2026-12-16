	private IEnumerator ʽʲʵʻˀʴʺʲʳʼʴ()
	{
		int lastMeasure = 0;
		int lastSecond = -1;
		ʼˀˀʸʸʶʳʼʳʸʶ lastNote = null;
		while (true)
		{
			if (ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ < (double)ʾʵʻʳʷʴʼʲʻʶʷ.ʳʼʸʹʾʼʼʸʽˁʽ.ʲʸʷʽʵʷʶʲʿʽˀ + 0.20000000298023224)
			{
				yield return null;
				continue;
			}
			ʼˀˀʸʸʶʳʼʳʸʶ ʼˀˀʸʸʶʳʼʳʸʶ2 = ʾʵʻʳʷʴʼʲʻʶʷ.ʹʿʴˁˀʷʶʹʼʽʳ;
			if (ʼˀˀʸʸʶʳʼʳʸʶ2 == null)
			{
				break;
			}
			if (ʼˀˀʸʸʶʳʼʳʸʶ2 != lastNote)
			{
				lastNote = ʼˀˀʸʸʶʳʼʳʸʶ2;
				if ((double)ʼˀˀʸʸʶʳʼʳʸʶ2.ʲʸʺʺʼʷʵʵʶʵˁ >= ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ + 10.0)
				{
					int noteMeasure = ʳʼʳʶʽʶʴʵʶʷʻ.ʽʽʼʴʵˀˀʺʷʴʸ(ʾʵʻʳʷʴʼʲʻʶʷ.ʹʿʴˁˀʷʶʹʼʽʳ);
					double startTime = ʾʵʻʳʷʴʼʲʻʶʷ.ʳʼʸʹʾʼʼʸʽˁʽ.ʲʸʷʽʵʷʶʲʿʽˀ;
					double endTime = ʼˀˀʸʸʶʳʼʳʸʶ2.ʲʸʺʺʼʷʵʵʶʵˁ;
					double timeDif = endTime - startTime;
					ʵˁʷʺʹʼˁʸʾʶʷ = true;
					ʾˁʺʴʼʻˁʵʴʵʸ.enabled = true;
					ʸʼʾʿʻʵʼʶʽʼˀ.enabled = true;
					ʼʷʿʷʼʹʵʽʽʶʸ.enabled = true;
					while (ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ < endTime)
					{
						int num = (int)(endTime - ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ);
						if (ʶˀʼʾʲʶʸʹʲʹʲ)
						{
							if (lastMeasure != ʳʼʳʶʽʶʴʵʶʷʻ.ʿʲʼʵˁʸʺʹʷʷʹ)
							{
								lastMeasure = ʳʼʳʶʽʶʴʵʶʷʻ.ʿʲʼʵˁʸʺʹʷʷʹ;
								ʸʼʾʿʻʵʼʶʽʼˀ.text = (noteMeasure - lastMeasure).ToString();
							}
						}
						else if (num != lastSecond)
						{
							lastSecond = num;
							ʸʼʾʿʻʵʼʶʽʼˀ.text = lastSecond.ToString();
						}
						ʾˁʺʴʼʻˁʵʴʵʸ.fillAmount = 1f - (float)((ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ - startTime) / timeDif);
						if (num <= 2)
						{
							ʶʶʶʲʼʶʹʾʺʺʵ.a = (float)(endTime - ˀʹʳʴʸʺʳʴʷʵʽ.ʲʻʺʹʺʲʷʾʻʺʹ) - 2f;
							ʼʷʿʷʼʹʵʽʽʶʸ.color = ʶʶʶʲʼʶʹʾʺʺʵ;
							ʸʼʾʿʻʵʼʶʽʼˀ.color = ʶʶʶʲʼʶʹʾʺʺʵ;
							ʾˁʺʴʼʻˁʵʴʵʸ.color = ʶʶʶʲʼʶʹʾʺʺʵ;
						}
						if (num <= 1)
						{
							break;
						}
						yield return null;
					}
					ʵˁʷʺʹʼˁʸʾʶʷ = false;
					ʼʷʿʷʼʹʵʽʽʶʸ.enabled = false;
					ʸʼʾʿʻʵʼʶʽʼˀ.enabled = false;
					ʾˁʺʴʼʻˁʵʴʵʸ.enabled = false;
					ʶʶʶʲʼʶʹʾʺʺʵ.a = 1f;
					ʼʷʿʷʼʹʵʽʽʶʸ.color = ʶʶʶʲʼʶʹʾʺʺʵ;
					ʸʼʾʿʻʵʼʶʽʼˀ.color = ʶʶʶʲʼʶʹʾʺʺʵ;
					ʾˁʺʴʼʻˁʵʴʵʸ.color = ʶʶʶʲʼʶʹʾʺʺʵ;
					continue;
				}
			}
			yield return null;
		}
		base.gameObject.SetActive(value: false);
	}

	public ʼˀˀʸʸʶʳʼʳʸʶ ʹʿʴˁˀʷʶʹʼʽʳ
	{
		get
		{
			if (ʺʸʶʿʷʿʻʼʹʵʹ >= ˀʶʵʾʻʹʲʿˀʻˀ.Count)
			{
				return null;
			}
			return ˀʶʵʾʻʹʲʿˀʻˀ[ʺʸʶʿʷʿʻʼʹʵʹ];
		}
	}

		while (ʺʸʶʿʷʿʻʼʹʵʹ < ˀʶʵʾʻʹʲʿˀʻˀ.Count)
		{
			ʼˀˀʸʸʶʳʼʳʸʶ ʼˀˀʸʸʶʳʼʳʸʶ4 = ˀʶʵʾʻʹʲʿˀʻˀ[ʺʸʶʿʷʿʻʼʹʵʹ];
			bool flag = false;
			ʼˀˀʸʸʶʳʼʳʸʶ.ˀˁˀʼʵʼˀʵʷʸʳ ˀˁˀʼʵʼˀʵʷʸʳ = ʼˀˀʸʸʶʳʼʳʸʶ4.ʾʽʶʻʸʾʳʴʿʳʲ.ʼˀʸʹʴʻʾʶʼʷˁ();
			while (ˀˁˀʼʵʼˀʵʷʸʳ.ʿʵʷʻʵʻʷʵʶʺʼ())
			{
				if (!ˀˁˀʼʵʼˀʵʷʸʳ.ʹʺʻʴˀʴʶʲʹʳʿ.ʼʹʴʶʵʼʻʼʻʴʷ)
				{
					flag = true;
					break;
				}
			}
			if (!flag)
			{
				ʺʸʶʿʷʿʻʼʹʵʹ += ʼˀˀʸʸʶʳʼʳʸʶ4.ˁʷʶʿʹʻʸʽʹʸʳ;
				ʳʼʸʹʾʼʼʸʽˁʽ = ʼˀˀʸʸʶʳʼʳʸʶ4;
				continue;
			}
			break;
		}

	public float ʲʸʷʽʵʷʶʲʿʽˀ => ʲʸʺʺʼʷʵʵʶʵˁ + ʻʾʺʸʾʹʿʳʴʸʽ;

		int num = (int)ʴʼʿʼʺʹʸʲʽʾʽ.ˀʳˁʻʵʺʻʳˁʸʽ / 3;
		bool isMIDIChart = GlobalVariables.ʷʲʺʷʻʳʾʶˁˀʷ.ʺʹʽʺʴʴʿʽʸʳˁ.isMIDIChart;

			float ʽʹʸʲˁʴʸˀʳʻʼ = 0f;
			if (!isMIDIChart || (isMIDIChart && item.ʵʹˀʽʺʼˁʴʼʵʺ > num))
			{
				ʽʹʸʲˁʴʸˀʳʻʼ = ʴʼʿʼʺʹʸʲʽʾʽ.ʸʳʾʸʼʹʽʾʿʸʵ(item.ʳʿʹʺʵʹʷʼʼʸʸ, item.ʳʿʹʺʵʹʷʼʼʸʸ + item.ʵʹˀʽʺʼˁʴʼʵʺ);
			}

	public double ʾʻʹʵʹʵʶʺʿˁʸ => ʲʻʺʹʺʲʷʾʻʺʹ + ʿʻʽʼʹʸˀʶʲʶʲ;

	public double ˁʶʾʹʽʾʼʳʷʺʽ => ʾʻʹʵʹʵʶʺʿˁʸ - ʷʲʻʺʽʳʺʺʾʹʴ;

	public void ʿʸʶˁʷˁʼʳʶʴʸ()
	{
		ʺʲʽʾʻˀʽʶʵʿʾ = BassAudioManager.ʷʲʺʷʻʳʾʶˁˀʷ.ʴʴʳʶʺʴʾʲʸʶˀ() / (double)ʳʷʴʺʳʹʷʾʲʷʾ;
		ʲʻʺʹʺʲʷʾʻʺʹ += Time.deltaTime * ˁʻʷʵˁʳʿʳʺʸʷ;

		ʼˁʸʹʽʺˀʺˁʾʻ.ʽʸʿʹʾʹʼʹʶʽʹ = ʹʺʽˁʽˁˀʼʶʷʼ.ʳʷʴʺʳʹʷʾʲʷʾ.GetFloatPercent;
		ʺʿʵʴʷʸʳʶʷʾʻ = (ʲʻʺʹʺʲʷʾʻʺʹ = ʼˁʸʹʽʺˀʺˁʾʻ.ˁʶʾʹʽʾʼʳʷʺʽ);

	public void ʼʺʾʼˁʼʹˁˁʷʻ(ʿʿʻʼʵʹʶˁʻʳʽ ʷʹʿʽʼʹʴʹʵʺˀ)
	{
		ʷʹʿʽʼʹʴʹʵʺˀ.ʴʼʿʼʺʹʸʲʽʾʽ = ʿʹʾʽʻʵʳʴʽʺʴ;
		ʷʹʿʽʼʹʴʹʵʺˀ.ʴˁʶʳʳʹʽʴʳʽʵ = this;
		ʿʿʻʼʵʹʶˁʻʳʽ ʿʿʻʼʵʹʶˁʻʳʽ2 = ((ʲʿʺʾʻʵˁʽʻʴʸ.Count > 0) ? ʲʿʺʾʻʵˁʽʻʴʸ[ʲʿʺʾʻʵˁʽʻʴʸ.Count - 1] : null);
		if (ʿʿʻʼʵʹʶˁʻʳʽ2 != null)
		{
			ʿʿʻʼʵʹʶˁʻʳʽ2.ʸʿʹˁʴˁʷʸʼʺʷ = ʷʹʿʽʼʹʴʹʵʺˀ;
			ʷʹʿʽʼʹʴʹʵʺˀ.ˁˀˁʼʽʸʼʳʾʹʼ = ʿʿʻʼʵʹʶˁʻʳʽ2;
		}
		ʲʿʺʾʻʵˁʽʻʴʸ.Add(ʷʹʿʽʼʹʴʹʵʺˀ);
	}
