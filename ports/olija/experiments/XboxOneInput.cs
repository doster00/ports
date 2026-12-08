using System.Collections.Generic;
using UnityEngine;

public class XboxOneInput : BSInput
{
	private void Awake()
	{
		BSInput.Inst = this;
	}

	private void Start()
	{
		ConfigureActiveControllers();
	}

	public override int GetNumControllers()
	{
		return BSInput.m_inputList.Length;
	}

	public override BSController GetController(int index)
	{
		if (index < 0 || index > BSInput.m_inputList.Length)
		{
			return null;
		}
		for (int i = 0; i < BSInput.m_inputList.Length; i++)
		{
			if (BSInput.m_inputList[i].PlayerID() == index)
			{
				return BSInput.m_inputList[i];
			}
		}
		return null;
	}

	public BSXboxOneController.ControllerTypes GetControllerType(int index)
	{
		return ((BSXboxOneController)BSInput.m_inputList[index]).GetControllerType();
	}

	private void ConfigureActiveControllers()
	{
		List<BSController> list = new List<BSController>();
		for (int i = 0; i < 8; i++)
		{
			BSController item = null;
			if (Application.platform != RuntimePlatform.Android)
			{
				item = new BSXboxOneController(i);
			}
			list.Add(item);
		}
		BSInput.m_inputList = list.ToArray();
	}

	public override void ShowControllerSupport(int min, bool ignoreIfMin = false)
	{
	}

	public void Update()
	{
		for (int i = 0; i < BSInput.m_inputList.Length; i++)
		{
			BSInput.m_inputList[i].Update();
		}
	}
}
You are not using the latest version of the tool, please update.
Latest version is '11.2.0.10050' (yours is '9.1.0.7988')
