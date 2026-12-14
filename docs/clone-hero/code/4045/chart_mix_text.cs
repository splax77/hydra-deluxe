	private void ʳˁʷʸʽʴʵʶʳˀʾ(ref ʿʵʵˀˁʸʿʸʹʽʷ P_0)
	{
		uint num = ˀʸʶˀʾʷʻʸˁʹʺ(ref P_0);
		if (num < P_0.lastOffset)
		{
			ʷʽʻʻʿʵˀˁʽʳʶ.ʼʶʼʲʲʼʷʾʹʿʳ(ʿʹʾʽʻʵʳʴʽʺʴ, P_0.fullChart, P_0.position, $"A track event occuring at offset {num} is out of order. It comes after the track event at {P_0.lastOffset} which is illegal.");
		}
		P_0.lastOffset = num;
		ˀʳʲʶʺʺʸʾʻʳʿ(P_0.fullChart, P_0.position);
		P_0.position += 5;
		switch (P_0.fullChart[P_0.position - 2])
		{
		case 'N':
			ʿʳʹˀʶʲˁʳˀʽʲ(num, ref P_0);
			break;
		case 'S':
			ʾʾʶˀʳʴʺˁʹˁʿ(num, ref P_0);
			break;
		case 'E':
			ʹʼˀʺʳʼʴʸʻʲʳ(num, ref P_0);
			break;
		default:
			ʷʽʻʻʿʵˀˁʽʳʶ.ʸˀʹʺʶʳʴʿʾʻʵ(ʿʹʾʽʻʵʳʴʽʺʴ, P_0.fullChart, P_0.position);
			return;
		}
		ʶʺʲʽʾˁʼʽʼʼʼ(ref P_0);
	}

	private uint ˀʸʶˀʾʷʻʸˁʹʺ(ref ʿʵʵˀˁʸʿʸʹʽʷ P_0)
	{
		uint num = 0u;
		while (true)
		{
			char c = P_0.fullChart[P_0.position];
			if (c < '0' || c > '9')
			{
				break;
			}
			num *= 10;
			num += (uint)(c - 48);
			int position = P_0.position + 1;
			P_0.position = position;
		}
		return num;
	}

	private void ʹʼˀʺʳʼʴʸʻʲʳ(uint ʻʴʲʳʴʽʹʸʵʸʼ, ref ʿʵʵˀˁʸʿʸʹʽʷ P_1)
	{
		int num = P_1.position;
		while (true)
		{
			char c = P_1.fullChart[P_1.position];
			if (c == '\n' || c == '\r')
			{
				break;
			}
			int position = P_1.position + 1;
			P_1.position = position;
		}
		int length = P_1.position - num;
		string text = P_1.fullChart.Substring(num, length);

	public void ʼʺʾʼˁʼʹˁˁʷʻ(ʾʽʻʼˀʶʴʺʿʹʾ ʷʹʿʽʼʹʴʹʵʺˀ)
	{
		ʷʹʿʽʼʹʴʹʵʺˀ.ʴʼʿʼʺʹʸʲʽʾʽ = ʿʹʾʽʻʵʳʴʽʺʴ;
		ʺʿʺʽʽʶʻʺʺʷʺ.Add(ʷʹʿʽʼʹʴʹʵʺˀ);
	}

	public ˀʺʷʺʵʾʼʿʹʼʸ(ʷʽʻʻʿʵˀˁʽʳʶ ʴʼʿʼʺʹʸʲʽʾʽ, ʷʽʻʻʿʵˀˁʽʳʶ.ʼˀʼʳʴˁʳʾʲˁʾ ʷʻʺʼʴʶʴʳʽʺʿ, ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ ʵʽˀˁʿʿʷʿʶˁʺ)
	{
		<ʲʲˁˀʴʹˀʻʹʾʻ>k__BackingField = new List<ʲʿˁʴʳʽʷʿʳʿˀ>();
		<ʿʴˁʸʼʼʺʳʹʽʸ>k__BackingField = new List<ʵʷʸʷʾʻˀʹʼʲˀ>();
		<ʾʾʾʿʹˁʼʻʸʺʼ>k__BackingField = new List<ʾʽʻʼˀʶʴʺʿʹʾ>();
		base..ctor();
		ʿʹʾʽʻʵʳʴʽʺʴ = ʴʼʿʼʺʹʸʲʽʾʽ;
		ʲʿʺʾʻʵˁʽʻʴʸ = new List<ʿʿʻʼʵʹʶˁʻʳʽ>();
		ʳʿʴʵʴʾˀʸʳʶʶ = new List<ʼʽʳʵʴʷʾʼʽˁʷ>();
		ʹʺʼʿʲʸʹʺʲʶʹ = new List<ʻˀˁʸʾʲʹʲʶʸʴ>();
		ʸʶʳʸʸʲʶʺʼʽʳ = new List<ʳʹʺˁʲʵʳˀʸʿʶ>();
		this.ʷʻʺʼʴʶʴʳʽʺʿ = ʷʻʺʼʴʶʴʳʽʺʿ;
		this.ʵʽˀˁʿʿʷʿʶˁʺ = ʵʽˀˁʿʿʷʿʶˁʺ;
	}

	public static int ʹʴʳʿʾʻʷʼʷʵʷ(ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ ʺʺʷʴʼʽʷʽʺʽʵ)
	{
		return ʺʺʷʴʼʽʷʽʺʽʵ switch
		{
			ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Easy => 0, 
			ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Medium => 1, 
			ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Hard => 2, 
			ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Expert => 3, 
			_ => 3, 
		};
	}

	public static ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ ʻˁˁʿʶʷʴˀʵʻʺ(int ʺʺʲʽʵˁʳʲʴʳʵ)
	{
		return ʺʺʲʽʵˁʳʲʴʳʵ switch
		{
			0 => ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Easy, 
			1 => ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Medium, 
			2 => ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Hard, 
			3 => ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Expert, 
			_ => ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ.Expert, 
		};
	}
