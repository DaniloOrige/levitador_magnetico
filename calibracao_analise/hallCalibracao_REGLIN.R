dados <- read.csv("Duty0.csv/", header = TRUE, sep = ",", dec = ",")

if (is.character(dados[, 4])) {
  dados[, 4] <- as.numeric(gsub(",", ".", dados[, 4]))
}

# Nomeando corretamente todas as colunas
names(dados)[1] <- "Duty_Porcentagem"
names(dados)[3] <- "Tensao_ADC_V"
names(dados)[4] <- "Campo_Gauss"

# Normaliza Duty Cycle apenas se ainda estiver em escala 0 a 100
if (max(dados$Duty_Porcentagem, na.rm = TRUE) > 1) {
  dados$Duty_Porcentagem <- dados$Duty_Porcentagem / 100
}

# Ajuste dos modelos
modelo_reglin <- lm(Tensao_ADC_V ~ poly(Duty_Porcentagem, 1, raw = TRUE), data = dados)
modelo_poly2  <- lm(Tensao_ADC_V ~ poly(Duty_Porcentagem, 2, raw = TRUE), data = dados)
modelo_poly3  <- lm(Tensao_ADC_V ~ poly(Duty_Porcentagem, 3, raw = TRUE), data = dados)


summary(modelo_reglin)
summary(modelo_poly2)
summary(modelo_poly3)

anova(modelo_reglin, modelo_poly2, modelo_poly3)

plot(dados$Duty_Porcentagem, dados$Tensao_ADC_V,
     xlab = "Duty Cycle", ylab = "Tensão ADC (V)",
     main = "Comparação dos modelos",
     pch = 19, col = cores_sentido)

duty_seq <- seq(0, 1, length.out = 200)

lines(duty_seq, predict(modelo_reglin, newdata = data.frame(Duty_Porcentagem = duty_seq)),
      col = "darkgreen", lwd = 3, lty = 3)
lines(duty_seq, predict(modelo_poly2, newdata = data.frame(Duty_Porcentagem = duty_seq)),
      col = "blue", lwd = 3, lty = 2)
lines(duty_seq, predict(modelo_poly3, newdata = data.frame(Duty_Porcentagem = duty_seq)),
      col = "red", lwd = 3, lty = 1)

legend("topleft",
       legend = c("Medição", "Regressão Linear", "Polinômio 2º Grau", "Polinômio 3º Grau"),
       col = c("gray40", "darkgreen", "blue", "red"),
       pch = c(19, NA, NA, NA),
       lty = c(NA, 3, 2, 1),
       lwd = 2)

