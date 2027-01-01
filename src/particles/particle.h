
class IParticle
{

	bool remove_me{ false };
	double removal_time;

public:

	IParticle(double removal_time) : removal_time(removal_time) {}

	~IParticle() = default;

	/*
	 *	Update position of particle
	 */
	virtual void move(double timestep) = 0;

	/*
	 * Set particle velocity
	 */
	virtual void set_velocity(const sf::Vector2f& velocity) = 0;

	/*
	 * Return the particle position
	 */
	virtual sf::Vector2f get_position() const = 0;

	/*
	 * Return the particle velocity
	 */
	virtual sf::Vector2f get_velocity() const = 0;

	/*
	 * For removing particles
	 */
	void mark_for_removal() { remove_me = true; }
	bool is_marked_for_removal() const { return remove_me; }
	bool to_be_removed(double curr_time) const { return remove_me || removal_time < curr_time; }
	double get_removal_time() const { return removal_time; }
};
