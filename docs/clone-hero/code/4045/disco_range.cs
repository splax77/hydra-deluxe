	public static (int minIndex, int maxIndex) ʾˁʲʻʹʽʶʹʶʲʹ<T>(IList<T> ʶʿʿʸʹʵʺʵʵˁʺ, uint ʶʴʲˀʺˁʷʸʶʽʵ, uint ʹʲʻʾʴʿʽʶʻʿʳ) where T : ʼʺˀʲʺˀʼˁʽʸʸ
	{
		if (ʶʴʲˀʺˁʷʸʶʽʵ > ʹʲʻʾʴʿʽʶʻʿʳ || ʶʿʿʸʹʵʺʵʵˁʺ.Count < 1)
		{
			return (minIndex: -1, maxIndex: -1);
		}
		int i = ʹʶʿʿʳʼʼʲʿʿʼ(ʶʴʲˀʺˁʷʸʶʽʵ, ʶʿʿʸʹʵʺʵʵˁʺ);
		int j = ʹʶʿʿʳʼʼʲʿʿʼ(ʹʲʻʾʴʿʽʶʻʿʳ, ʶʿʿʸʹʵʺʵʵˁʺ);
		if (i == -1 || j == -1)
		{
			return (minIndex: -1, maxIndex: -1);
		}
		for (; i < ʶʿʿʸʹʵʺʵʵˁʺ.Count && ʶʿʿʸʹʵʺʵʵˁʺ[i].ʳʿʹʺʵʹʷʼʼʸʸ < ʶʴʲˀʺˁʷʸʶʽʵ; i++)
		{
		}
		if (i > ʶʿʿʸʹʵʺʵʵˁʺ.Count - 1)
		{
			return (minIndex: -1, maxIndex: -1);
		}
		while (i - 1 >= 0 && ʶʿʿʸʹʵʺʵʵˁʺ[i - 1].ʳʿʹʺʵʹʷʼʼʸʸ >= ʶʴʲˀʺˁʷʸʶʽʵ)
		{
			i--;
		}
		while (j >= 0 && ʶʿʿʸʹʵʺʵʵˁʺ[j].ʳʿʹʺʵʹʷʼʼʸʸ > ʹʲʻʾʴʿʽʶʻʿʳ)
		{
			j--;
		}
		if (j < 0)
		{
			return (minIndex: -1, maxIndex: -1);
		}
		for (; j + 1 < ʶʿʿʸʹʵʺʵʵˁʺ.Count && ʶʿʿʸʹʵʺʵʵˁʺ[j + 1].ʳʿʹʺʵʹʷʼʼʸʸ <= ʹʲʻʾʴʿʽʶʻʿʳ; j++)
		{
		}
		if (i > j)
		{
			return (minIndex: -1, maxIndex: -1);
		}
		return (minIndex: i, maxIndex: j + 1);
	}

	public ʼʺˀʲʺˀʼˁʽʸʸ(uint ʴʼʵʹʸʻʴʻʾʼʼ)
	{
		ʳʿʹʺʵʹʷʼʼʸʸ = ʴʼʵʹʸʻʴʻʾʼʼ;
	}

	public static int ʹʶʿʿʳʼʼʲʿʿʼ<T>(uint ʳʿʹʺʵʹʷʼʼʸʸ, IList<T> ˀʾʵʾʼʼʿʾʶʶʽ) where T : ʼʺˀʲʺˀʼˁʽʸʸ
	{
		int num = 0;
		int num2 = ˀʾʵʾʼʼʿʾʶʶʽ.Count - 1;
		int result = -1;
		while (num <= num2)
		{
			int num3 = (num + num2) / 2;
			result = num3;
			if (ˀʾʵʾʼʼʿʾʶʶʽ[num3].ʳʿʹʺʵʹʷʼʼʸʸ == ʳʿʹʺʵʹʷʼʼʸʸ)
			{
				break;
			}
			if (ˀʾʵʾʼʼʿʾʶʶʽ[num3].ʳʿʹʺʵʹʷʼʼʸʸ < ʳʿʹʺʵʹʷʼʼʸʸ)
			{
				num = num3 + 1;
			}
			else
			{
				num2 = num3 - 1;
			}
		}
		return result;
	}
