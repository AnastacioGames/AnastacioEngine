# Textos de UI vindos da Range 1.8: partículas de jogo (grama, orientação de instância) e textura Image Array.
# Ordem de cada linha: ingles (texto do codigo), pt_BR, es, ru. es/ru pedem revisao nativa.

TABLE = (
    ("Grass Shader", "Shader de grama", "Shader de césped", "Шейдер травы"),
    ("Grow grass at the hair roots using the active particle image texture", "Faz crescer grama nas raízes dos fios usando a textura de imagem ativa da partícula", "Hace crecer césped en las raíces del pelo usando la textura de imagen activa de la partícula", "Выращивает траву у корней волос, используя активную текстуру-изображение частиц"),
    ("Scene Lighting", "Iluminação da cena", "Iluminación de la escena", "Освещение сцены"),
    ("Shade grass with scene lights and world ambient color", "Ilumina a grama com as luzes da cena e a cor ambiente do World", "Ilumina el césped con las luces de la escena y el color ambiente del World", "Освещает траву светом сцены и фоновым цветом World"),
    ("LOD Start", "Início do LOD", "Inicio del LOD", "Начало LOD"),
    ("Distance up to which all grass blades are visible", "Distância até a qual todas as folhas de grama ficam visíveis", "Distancia hasta la que todas las hojas de césped son visibles", "Расстояние, до которого видны все травинки"),
    ("LOD End", "Fim do LOD", "Fin del LOD", "Конец LOD"),
    ("Distance at which the last grass blade disappears (zero uses 100)", "Distância em que a última folha de grama some (zero usa 100)", "Distancia a la que desaparece la última hoja de césped (cero usa 100)", "Расстояние, на котором исчезает последняя травинка (ноль = 100)"),
    ("Viewport Instance Limit", "Limite de instâncias na viewport", "Límite de instancias en la vista", "Лимит экземпляров во вьюпорте"),
    ("Maximum hair instances to draw in the viewport (zero draws all)", "Máximo de instâncias de fios desenhadas na viewport (zero desenha todas)", "Máximo de instancias de pelo dibujadas en la vista (cero dibuja todas)", "Максимум экземпляров волос во вьюпорте (ноль — все)"),
    ("Instance Orientation", "Orientação da instância", "Orientación de la instancia", "Ориентация экземпляра"),
    ("Rotate the model in local space after alignment to the hair", "Gira o modelo no espaço local depois de alinhá-lo ao fio", "Gira el modelo en espacio local después de alinearlo al pelo", "Поворачивает модель в локальном пространстве после выравнивания по волосу"),
    ("Random Size", "Tamanho aleatório", "Tamaño aleatorio", "Случайный размер"),
    ("Image Array", "Matriz de imagens", "Matriz de imágenes", "Массив изображений"),
    ("Image layers blended by stencil images (Range Engine 1.8)", "Camadas de imagem misturadas por imagens de stencil (Range Engine 1.8)", "Capas de imagen mezcladas por imágenes de stencil (Range Engine 1.8)", "Слои изображений, смешанные по трафаретам (Range Engine 1.8)"),
)

PT_BR = {en: pt for en, pt, es, ru in TABLE}
ES = {en: es for en, pt, es, ru in TABLE}
RU = {en: ru for en, pt, es, ru in TABLE}
