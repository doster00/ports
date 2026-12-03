# Triagem dos NSPs de Animal Well

Em 01/12/2026, leitura local da tabela PFS0 e do manifesto XML externo. Os quatro NCAs de cada pacote (programa, controle, informações legais e metadados) têm tamanhos e SHA-256 iguais aos declarados no respectivo manifesto. Os metadados da atualização apontam para o título base `010020D01AD24000`. Isso verifica a consistência dos containers. Os módulos e seus build IDs ainda precisam ser verificados.

| Pacote | Versão XML | Bytes | SHA-256 do NSP |
|---|---:|---:|---|
| Base `010020D01AD24000` | 0 | 38340884 | `1382786f988e3555506e9c70cee6a350ce01c57894a47851038049d8e1442c8d` |
| Atualização `010020D01AD24800` | 655360 | 38573334 | `501f1e1d6f21ee503a06418dc2db3c543eef6e5dd491b495edd7cadb6baffd80` |

O perfil do nxnative associa a atualização `655360` à versão 1.0.10 e registra os módulos `main` e `sdk`. O DroidPlay Core (`f9c4792d9a86ba67381562739c069f40d037943f`) contém esse perfil e uma interface de execução para Android. Seu aplicativo Linux x86-64 prepara builds para Android. O runtime precisa de adaptação ao dArkOS. [Perfil Animal Well](https://github.com/seedds/nxnative/blob/main/dm/games/010020D01AD24000/README.md) · [DroidPlay Core](https://github.com/enjoyerofslop/droidplay-core/tree/f9c4792d9a86ba67381562739c069f40d037943f)
