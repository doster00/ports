using System;
using System.Collections.Generic;
using System.IO;
using UnityEngine;
using UnityEngine.UI;

public class SC_OlijaSaveStateLoader : MonoBehaviour
{
	public bool OpenSubMenu;

	public float DeleteTimer;

	public Text Text;

	public Text SubList2;

	public Text LayoutListText;

	public Image Background;

	public List<string> Variables;

	private SC_OlijaSaveState oss;

	private List<string> SaveList = new List<string>();

	private List<string> FileList = new List<string>();

	private int curIndex2;

	private int currentIndex = -1;

	private int topIndex;

	private List<MLayout> layouts;

	private int curIndex3;

	private int topIndex3;

	private int editType;

	private void Start()
	{
		Text.text = "";
		Background.rectTransform.sizeDelta = new Vector2(Screen.width, 0f);
		oss = UnityEngine.Object.FindObjectOfType<SC_OlijaSaveState>();
	}

	private void LoadSaveList()
	{
		SaveList = new List<string>();
		FileList = new List<string>();
		FileInfo[] files = new DirectoryInfo(Application.streamingAssetsPath + "/SaveStates/" + MLoader.Inst.GameFolderName + "/").GetFiles();
		Array.Sort(files, delegate(FileInfo a, FileInfo b)
		{
			string text = "";
			string strA = "" + a.Name;
			text += b.Name;
			return string.Compare(strA, text);
		});
		for (int num = 0; num < files.Length; num++)
		{
			if (files[num].Extension == ".json")
			{
				FileList.Add(files[num].FullName);
				SaveList.Add(files[num].Name);
			}
		}
		if (files.Length != 0)
		{
			currentIndex = 0;
		}
	}

	private bool UpArrow()
	{
		if (Input.GetKeyDown(KeyCode.UpArrow))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButtonDown(BSController.BSKey.DUp))
			{
				return true;
			}
		}
		return false;
	}

	private bool PageUp()
	{
		if (Input.GetKeyDown(KeyCode.PageUp))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButtonDown(BSController.BSKey.LB))
			{
				return true;
			}
		}
		return false;
	}

	private bool PageDown()
	{
		if (Input.GetKeyDown(KeyCode.PageDown))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButtonDown(BSController.BSKey.RB))
			{
				return true;
			}
		}
		return false;
	}

	private bool DownArrow()
	{
		if (Input.GetKeyDown(KeyCode.DownArrow))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButtonDown(BSController.BSKey.DDown))
			{
				return true;
			}
		}
		return false;
	}

	private bool Selected()
	{
		if (Input.GetKeyDown(KeyCode.Return))
		{
			return true;
		}
		if (Input.GetKeyDown(KeyCode.KeypadEnter))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButtonDown(BSController.BSKey.A))
			{
				return true;
			}
		}
		return false;
	}

	private bool OpenMenuUp()
	{
		if (Input.GetKeyUp(KeyCode.Insert))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButton(BSController.BSKey.LS) && BSInput.Inst.GetController(i).GetButton(BSController.BSKey.RS))
			{
				return false;
			}
		}
		return true;
	}

	private bool OpenMenuPressed()
	{
		if (Input.GetKey(KeyCode.Insert))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButton(BSController.BSKey.LS) && BSInput.Inst.GetController(i).GetButton(BSController.BSKey.RS))
			{
				return true;
			}
		}
		return false;
	}

	private bool RightArrow()
	{
		if (Input.GetKeyDown(KeyCode.RightArrow))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButtonDown(BSController.BSKey.DRight))
			{
				return true;
			}
		}
		return false;
	}

	private bool LeftArrow()
	{
		if (Input.GetKeyDown(KeyCode.LeftArrow))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButtonDown(BSController.BSKey.DLeft))
			{
				return true;
			}
		}
		return false;
	}

	private bool CloseMenuButton()
	{
		if (Input.GetKeyDown(KeyCode.Insert))
		{
			return true;
		}
		for (int i = 0; i < BSInput.Inst.GetNumControllers(); i++)
		{
			if (BSInput.Inst.GetController(i).GetButtonDown(BSController.BSKey.B))
			{
				return true;
			}
		}
		return false;
	}

	private bool UpdateSpecialVarMenu(bool edit)
	{
		if (edit)
		{
			if (UpArrow())
			{
				curIndex2 = (curIndex2 - 1 + Variables.Count) % Variables.Count;
			}
			if (DownArrow())
			{
				curIndex2 = (curIndex2 + 1) % Variables.Count;
			}
		}
		string text = "";
		for (int i = 0; i < Variables.Count; i++)
		{
			text = ((!edit || curIndex2 != i) ? (text + "  ") : (text + "<color=yellow>> "));
			text += Variables[i];
			if (MRuntime.Inst.global_var_dict.TryGetValue(Variables[i], out var value))
			{
				if (edit && curIndex2 == i && Selected())
				{
					value._floatdata = 1f - value._floatdata;
				}
				string text2 = ((value._floatdata != 0f) ? "ON" : "off");
				text = text + " (" + text2 + ") ";
			}
			if (edit && curIndex2 == i)
			{
				text += "</color>";
			}
			text += "\n";
		}
		SubList2.text = text;
		return false;
	}

	private bool UpdateSaveStateMenu(bool edit)
	{
		if (edit)
		{
			if (UpArrow())
			{
				currentIndex = Mathf.Max(currentIndex - 1, 0);
			}
			if (PageUp())
			{
				currentIndex = Mathf.Max(currentIndex - 9, 0);
			}
			if (currentIndex < topIndex)
			{
				topIndex = currentIndex;
			}
			if (DownArrow())
			{
				currentIndex = Mathf.Min(currentIndex + 1, SaveList.Count - 1);
			}
			if (PageDown())
			{
				currentIndex = Mathf.Min(currentIndex + 9, SaveList.Count - 1);
			}
			if (topIndex + 9 <= currentIndex)
			{
				topIndex = currentIndex - 9;
			}
		}
		string text = "";
		for (int i = topIndex; i < Mathf.Min(SaveList.Count, topIndex + 10); i++)
		{
			text = ((!edit || currentIndex != i) ? (text + "  ") : (text + "<color=yellow>> "));
			text = text + SaveList[i].Substring(0, SaveList[i].Length - 6) + "\n";
			if (edit && currentIndex == i)
			{
				text += "</color>";
			}
		}
		Text.text = text;
		if (edit && Selected())
		{
			oss.LoadFromFile(FileList[currentIndex]);
			return true;
		}
		return false;
	}

	private void LoadLayouts()
	{
		if (layouts != null && layouts.Count > 0)
		{
			return;
		}
		layouts = new List<MLayout>();
		foreach (MLayout value in MRuntime.Inst.layouts.Values)
		{
			layouts.Add(value);
		}
	}

	private bool UpdateLayoutsMenu(bool edit)
	{
		if (edit)
		{
			if (UpArrow())
			{
				curIndex3 = Mathf.Max(curIndex3 - 1, 0);
			}
			if (PageUp())
			{
				curIndex3 = Mathf.Max(curIndex3 - 9, 0);
			}
			if (curIndex3 < topIndex3)
			{
				topIndex3 = curIndex3;
			}
			if (DownArrow())
			{
				curIndex3 = Mathf.Min(curIndex3 + 1, layouts.Count - 1);
			}
			if (PageDown())
			{
				curIndex3 = Mathf.Min(curIndex3 + 9, layouts.Count - 1);
			}
			if (topIndex3 + 9 <= curIndex3)
			{
				topIndex3 = curIndex3 - 9;
			}
		}
		string text = "";
		for (int i = topIndex3; i < Mathf.Min(layouts.Count, topIndex3 + 10); i++)
		{
			text = ((!edit || curIndex3 != i) ? (text + "  ") : (text + "<color=yellow>> "));
			text = text + layouts[i].name + "\n";
			if (edit && curIndex3 == i)
			{
				text += "</color>";
			}
		}
		LayoutListText.text = text;
		if (edit && Selected())
		{
			MRuntime.Inst.changelayout = layouts[curIndex3];
			return true;
		}
		return false;
	}

	private void Update()
	{
		if (OpenMenuPressed())
		{
			DeleteTimer += Time.deltaTime;
			if (DeleteTimer > 1f)
			{
				MLoader.Inst.enabled = false;
				OpenSubMenu = true;
				LoadLayouts();
				LoadSaveList();
				DeleteTimer = 0f;
			}
		}
		else if (OpenMenuUp())
		{
			DeleteTimer = 0f;
		}
		RectTransform rectTransform = Background.rectTransform;
		if (OpenSubMenu)
		{
			if (rectTransform.sizeDelta.y < 400f)
			{
				float num = Mathf.Min(400f, rectTransform.sizeDelta.y + Time.deltaTime * 800f);
				rectTransform.sizeDelta = new Vector2(rectTransform.sizeDelta.x, num);
				rectTransform.anchoredPosition = new Vector2(rectTransform.anchoredPosition.x, (0f - num) / 2f);
			}
			if (RightArrow())
			{
				editType = (editType + 1) % 3;
			}
			else if (LeftArrow())
			{
				editType = (editType + 2) % 3;
			}
			if ((UpdateSpecialVarMenu(editType == 1) | UpdateLayoutsMenu(editType == 2) | UpdateSaveStateMenu(editType == 0)) || CloseMenuButton())
			{
				Text.text = "";
				SubList2.text = "";
				LayoutListText.text = "";
				OpenSubMenu = false;
				MLoader.Inst.enabled = true;
			}
		}
		else if (rectTransform.sizeDelta.y > 0f)
		{
			float num2 = Mathf.Max(0f, rectTransform.sizeDelta.y - Time.deltaTime * 800f);
			rectTransform.sizeDelta = new Vector2(rectTransform.sizeDelta.x, num2);
			rectTransform.anchoredPosition = new Vector2(rectTransform.anchoredPosition.x, (0f - num2) / 2f);
		}
	}
}
You are not using the latest version of the tool, please update.
Latest version is '11.2.0.10050' (yours is '9.1.0.7988')
