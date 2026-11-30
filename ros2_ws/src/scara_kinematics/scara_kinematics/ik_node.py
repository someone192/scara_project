import math
import logging 
from builtin_interfaces.msg import Duration


logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s - %(name)s - %(levelname)s - %(message)s"
)

logger = logging.getLogger(__name__)

def fk(q1: float, q2: float, l1: float, l2: float) -> tuple[float, float]:
    """Углы суставов (рад) -> положение конца (x, y) в метрах."""
    x = l1 * math.cos(q1) + l2 * math.cos(q1 + q2)
    y = l1 * math.sin(q1) + l2 * math.sin(q1 + q2)
    return x, y

def ik(x: float, y: float, L1: float, L2:float, q1_p: float, q2_p: float, elbow: int = -1) -> tuple[list[float], list[float], list[float], Duration]:
    
    v_max_1 = 1.0
    v_max_2 = 1.0
    a_max_1 = 2.0
    a_max_2 = 2.0

    c2 = (x ** 2 + y ** 2 - L1 ** 2 - L2 ** 2) / (2*L1*L2)
    if abs(c2) > 1.0 + 1e-9:
        logger.error("GOAL UNREACHABLE")
        return None

    c2 = max(-1.0, min(1.0, c2))
    q2 = elbow * math.acos(c2)
    q1 = - (math.atan2(y, x) - math.atan2(L2 * math.sin(q2), L1 + L2 * math.cos(q2)))

    d1 = q1 - q1_p
    d2 = q2 - q2_p

    T_v1 = (1.875 * abs(d1)) / v_max_1
    T_v2 = (1.875 * abs(d2)) / v_max_2

    T_a1 = math.sqrt((5.77 * abs(d1)) / a_max_1)
    T_a2 = math.sqrt((5.77 * abs(d2)) / a_max_2)

    T_1 = max(T_a1, T_v1)
    T_2 = max(T_a2, T_v2)

    T = max(T_1, T_2)

    sec, nanosec = divmod(int(T * 1e9), 1_000_000_000)

    T_out = Duration(sec=sec, nanosec=nanosec)

    return ([q1, q2], [0.0, 0.0], [0.0, 0.0], T_out)

def main() -> None:
    print('Hi from scara_kinematics.')


if __name__ == '__main__':
    main()