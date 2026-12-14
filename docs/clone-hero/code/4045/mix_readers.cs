		if ((text.StartsWith("mix") || text.StartsWith("[mix")) && text.Contains("drums"))
		{
			string[] array = text.Split(new char[1] { '_' });
			if (array.Length == 3)
			{
				_ = array[0];
				int ʺʺʲʽʵˁʳʲʴʳʵ = int.Parse(array[1]);
				ʶˀʵˁʹʿˀʶʿʲʾ.ʻˁˁʿʶʷʴˀʵʻʺ(ʺʺʲʽʵˁʳʲʴʳʵ);
				string text2 = array[2];
				if (text2.EndsWith("]"))
				{
					text2 = text2.Substring(0, text2.Length - 1);
				}
				ʼʺʾʼˁʼʹˁˁʷʻ(new ʾʽʻʼˀʶʴʺʿʹʾ(ʺʺʲʽʵˁʳʲʴʳʵ, text2, ʻʴʲʳʴʽʹʸʵʸʼ));
			}
		}
		else

			{
				if (textEvent.Text.Length > 5 && textEvent.Text.StartsWith("[mix "))
				{
					list2.Add(textEvent);

		for (int num14 = 0; num14 < list2.Count; num14++)
		{
			string[] array5 = list2[num14].Text.Substring(1, list2[num14].Text.Length - 2).Split(new char[1] { ' ' });
			if (array5.Length == 3)
			{
				string text = array5[0];
				int num15 = int.Parse(array5[1]);
				ʷʽʻʻʿʵˀˁʽʳʶ.ʺʿʹʷʴʷʴʽʿʴʷ ʵʽˀˁʿʿʷʿʶˁʺ7 = ʶˀʵˁʹʿˀʶʿʲʾ.ʻˁˁʿʶʷʴˀʵʻʺ(num15);
				string text2 = array5[2];
				if (text2.Substring(0, 5) == "drums" && text == "mix")
				{
					ʴʼʿʼʺʹʸʲʽʾʽ.ʸˁʸˁˀʸʵʴʶʼʷ(ʷʻʺʼʴʶʴʳʽʺʿ, ʵʽˀˁʿʿʷʿʶˁʺ7).ʼʺʾʼˁʼʹˁˁʷʻ(new ʾʽʻʼˀʶʴʺʿʹʾ(num15, text2, (uint)list2[num14].AbsoluteTime));
				}
			}
