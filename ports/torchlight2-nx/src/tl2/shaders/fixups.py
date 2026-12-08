# Correções GLSL 430 -> GLSL ES 3.20 do fonte do Torchlight II (aplicadas depois do cpp, por regex).
# GLSL 4.x aceita conversão implícita int->float; GLSL ES não. Cada linha: (padrão, troca), com o erro do
# glslangValidator que a motivou.
FIXUPS = [
    (r'\bNdL > 0 \)', 'NdL > 0.0 )'),            # '>' float x const int (Include_FixedFunction: luz)
    (r'\bmax\( 0, ', 'max( 0.0, '),               # 'max' sem sobrecarga (int, float): especular
    (r'\) \* ([24]);', r') * \1.0;'),              # MODULATE2X/4X: vec3/float * int
    (r'\(1-texSample\.a\)', '(1.0-texSample.a)'), # BLEND_TEXTURE_ALPHA: int - float
]
