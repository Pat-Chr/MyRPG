uniform float maximumBounceHeight;

void main()
{
	// Vertex alpha carries remaining lifetime, allowing all numbers to share one draw call.
	float progress = 1.0 - gl_Color.a;
	float phase;
	float height;
	if (progress < 0.5)
	{
		phase = progress / 0.5;
		height = maximumBounceHeight;
	}
	else if (progress < 0.8)
	{
		phase = (progress - 0.5) / 0.3;
		height = 13.0;
	}
	else
	{
		phase = (progress - 0.8) / 0.2;
		height = 5.0;
	}
	vec4 position = gl_Vertex;
	position.y -= height * 4.0 * phase * (1.0 - phase);
	gl_Position = gl_ModelViewProjectionMatrix * position;
	gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;
	float opacity = smoothstep(0.0, 0.06, progress) * (1.0 - smoothstep(0.8, 1.0, progress));
	gl_FrontColor = vec4(1.0, 1.0, 1.0, opacity);
}
