"""Parser checks using synthetic serial rows; no hardware data is included."""

import pytest

from telemetria_serie.lector_distancia import COLUMNAS_POR_DEFECTO, parsear


@pytest.mark.parametrize(
    "line",
    [
        "1,2431,45.2,CERCA,DETENIDA",
        "2,2631,-1.0,SIN_ECO,DETENIDA",
        "3,2831,220.0,LEJOS,EN_MARCHA",
        "4,3031,150.0,MEDIA,EN_MARCHA",
    ],
)
def test_parses_firmware_rows(line):
    row = parsear(line, COLUMNAS_POR_DEFECTO)
    assert row is not None
    assert isinstance(row["LECTURA"], int)
    assert isinstance(row["MILIS"], int)
    assert isinstance(row["DISTANCIA_CM"], float)


@pytest.mark.parametrize(
    "line",
    [
        "1,2431,45.2,CERCA",  # truncated row
        "x,2431,45.2,CERCA,DETENIDA",  # invalid counter
        "1,-1,45.2,CERCA,DETENIDA",  # invalid clock value
        "1,2431,NaN,CERCA,DETENIDA",
        "1,2431,Infinity,CERCA,DETENIDA",
        "1,2431,1.0,CERCA,DETENIDA",  # below the sensor's 2 cm range
        "1,2431,401.0,LEJOS,EN_MARCHA",  # above the sensor's 400 cm range
        "1,2431,45.2,UNKNOWN,DETENIDA",
        "1,2431,45.2,CERCA,UNKNOWN",
        "1,2431,45.2,LEJOS,DETENIDA",  # inconsistent zone and state
        "1,2431,-1.0,CERCA,DETENIDA",  # no-echo distance needs SIN_ECO
    ],
)
def test_rejects_invalid_or_inconsistent_rows(line):
    assert parsear(line, COLUMNAS_POR_DEFECTO) is None
