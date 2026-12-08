using System;
using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;

public class SC_LoadingAnimationOlija : MonoBehaviour
{
	public List<Sprite> textures;

	public float minSpeed;

	public float maxSpeed;

	public float speedIncrement;

	public Image backgroundRenderer;

	public Image loadingBarRenderer;

	private Material backgroundMaterial;

	private Material loadingBarMaterial;

	private AudioClip soundEffect;

	private AudioSource audioSource;

	private const float SCALED_PIXEL = 0.003125f;

	private float tempPercent;

	private float time;

	private int textureID;

	public float currentSpeed;

	private bool forcedAnimation;

	private void Start()
	{
		backgroundMaterial = new Material(backgroundRenderer.material);
		backgroundRenderer.material = backgroundMaterial;
		loadingBarMaterial = new Material(loadingBarRenderer.material);
		loadingBarRenderer.material = loadingBarMaterial;
		loadingBarMaterial.SetFloat("_Percent", 0.028125f);
		currentSpeed = minSpeed;
		soundEffect = (AudioClip)Resources.Load("Audio/CursorTiny2");
		audioSource = GetComponent<AudioSource>();
		UnityEngine.Random.InitState((int)DateTime.UtcNow.Ticks);
	}

	private void Update()
	{
		base.transform.localScale = new Vector3(1800f, 1000f, 77.77109f);
		if (!forcedAnimation)
		{
			time -= Time.deltaTime;
			if (time < 0f)
			{
				time += currentSpeed;
				textureID = (textureID + 1) % textures.Count;
				backgroundRenderer.sprite = textures[textureID];
				currentSpeed = Mathf.MoveTowards(currentSpeed, minSpeed, Time.deltaTime);
			}
			for (int i = 0; i < BSInput.m_inputList.Length; i++)
			{
				if (BSInput.m_inputList[i].AnyButtonDown())
				{
					IncrementAnimationSpeed();
				}
			}
		}
		float scalePercent = SC_LoadingBar.Inst.GetScalePercent();
		loadingBarRenderer.fillAmount = scalePercent;
	}

	public void IncrementAnimationSpeed()
	{
		currentSpeed = Mathf.Clamp(currentSpeed - speedIncrement, maxSpeed, minSpeed);
		StartCoroutine(ForceSpriteAnimation(2));
		audioSource.Play();
	}

	public void SetLoadingBarPercentage(float percentage)
	{
		loadingBarMaterial.SetFloat("_Percent", percentage);
	}

	private IEnumerator ForceSpriteAnimation(int count)
	{
		forcedAnimation = true;
		int i = 0;
		while (i < count)
		{
			textureID = (textureID + 1) % textures.Count;
			backgroundRenderer.sprite = textures[textureID];
			int num = i + 1;
			i = num;
			yield return null;
		}
		forcedAnimation = false;
	}
}
You are not using the latest version of the tool, please update.
Latest version is '11.2.0.10050' (yours is '9.1.0.7988')
