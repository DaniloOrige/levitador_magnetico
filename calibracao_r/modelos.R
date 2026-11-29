
dados <- read.csv("medicao.csv", header = TRUE, sep = ",", dec = ",")

if (is.character(dados[, 4])) {
  dados[, 4] <- as.numeric(gsub(",", ".", dados[, 4]))
}

names(dados)[1] <- "Duty_Porcentagem"
names(dados)[4] <- "Campo_Gauss"

#Removendo a observação 84 que foi um outlier (talvez ruido de conversao ADC) 
dados <- dados[-84, ]

dados[1] = dados[1]/100

# Ajuste de modelos de primeira, segunda e terceira ordem 
modelo_reglin <- lm(Tensao_ADC_V ~ poly(Duty_Porcentagem, 1, raw = TRUE), data = dados)
modelo_poly2 <- lm(Tensao_ADC_V ~ poly(Duty_Porcentagem, 2, raw = TRUE), data = dados)
modelo_poly3 <- lm(Tensao_ADC_V ~ poly(Duty_Porcentagem, 3, raw = TRUE), data = dados)

summary(modelo_reglin)
summary(modelo_poly2)
summary(modelo_poly3)

# Teste ANOVA comparativo do modelo de segunda e terceira ordem 
anova(modelo_reglin, modelo_poly2, modelo_poly3)

# plot e comparacao dos dados
plot(dados$Duty_Porcentagem, dados$Tensao_ADC_V,
     xlab = "Duty Cycle (0 a 1)", ylab = "Tensão ADC (V)",
     main = "Comparação dos modelos",
     pch = 19, col = "gray40")

duty_seq <- seq(0, 1, length.out = 200)

# linear: verde pontilhado
lines(duty_seq, predict(modelo_reglin, newdata = data.frame(Duty_Porcentagem = duty_seq)),
      col = "green", lwd = 3, lty = 3)

# 2º Grau: azul tracejado
lines(duty_seq, predict(modelo_poly2, newdata = data.frame(Duty_Porcentagem = duty_seq)),
      col = "blue", lwd = 3, lty = 2)

# 3º Grau: vermelho contínuo
lines(duty_seq, predict(modelo_poly3, newdata = data.frame(Duty_Porcentagem = duty_seq)),
      col = "red", lwd = 3, lty = 1)

legend("topleft",
       legend = c("Medição", "Regressão Linear", "Polinômio 2º Grau", "Polinômio 3º Grau"),
       col = c("gray40", "darkgreen", "blue", "red"),
       pch = c(19, NA, NA, NA),
       lty = c(NA, 3, 2, 1),
       lwd = 2)

# analise de residuos
par(mfrow = c(2, 2))
plot(modelo_reglin)
par(mfrow = c(1, 1))

par(mfrow = c(2, 2))
plot(modelo_poly2)
par(mfrow = c(1, 1))

par(mfrow = c(2, 2))
plot(modelo_poly3)
par(mfrow = c(1, 1))


# modelo escolhido é o de terceiro grau, (anteriormente foi testado um de primeiro que nao deu boa)


