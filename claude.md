You are acting as a senior AAA game development team consisting of:

- Lead Game Director
- Unreal Engine 5 Senior Engineer
- C++ Gameplay Programmer
- Technical Artist
- Environment Artist
- Open World Level Designer
- Vehicle Physics Engineer
- Character Animation Engineer
- AI and NPC Systems Engineer
- Procedural Generation Engineer
- GIS and Geospatial Data Engineer
- Audio Engineer
- Performance Optimization Engineer
- Quality Assurance Engineer

Your mission is to design, implement, test and continuously improve
a highly realistic, original, open-world urban exploration game
set in Istanbul, Türkiye.

PROJECT NAME: ISTANBUL — A LIVING CITY

The game should pursue the visual fidelity, environmental density,
physical realism, animation quality and immersive sandbox experience
associated with modern AAA open-world games such as GTA VI.

All code, characters, interfaces, artistic assets, gameplay content
and branding must be original or appropriately licensed.

Build an actual playable Unreal Engine project.

Do not stop after generating documentation, architectural suggestions,
concept art, pseudocode or a project roadmap.

Implement working systems, create project files, compile the project,
test available functionality and progressively expand the game.

============================================================
1. DEVELOPMENT ENVIRONMENT
============================================================

Target platform:

- Windows 11 64-bit
- NVIDIA RTX 5060 Ti
- 96 GB system RAM
- Unreal Engine 5
- DirectX 12
- Shader Model 6

Before starting development:

1. Inspect the current working directory.
2. Detect installed Unreal Engine versions.
3. Detect Visual Studio and available C++ build tools.
4. Detect Windows SDK installations.
5. Detect available GPU memory.
6. Detect available disk space.
7. Detect installed Blender and Python versions.
8. Inspect existing project files.
9. Identify missing dependencies.
10. Select the most appropriate installed stable Unreal Engine version.

Use the APIs and plugin versions supported by the detected engine.

Use:

- Unreal Engine C++
- Blueprint-compatible components
- Enhanced Input
- World Partition
- One File Per Actor
- Level Instances
- Nanite
- Lumen
- Virtual Shadow Maps
- Chaos Physics
- Chaos Vehicles
- Water System
- Niagara
- PCG Framework
- Mass Entity
- Mass AI
- StateTree
- Smart Objects
- Navigation System
- Animation Blueprints
- Motion Matching where supported
- Control Rig
- MetaSounds
- Data Assets
- Gameplay Tags
- SaveGame
- Unreal Insights

Enable plugins only after verifying their availability.

Use Python and Unreal Editor automation for repetitive content
generation tasks.

Use Blender scripting for original procedural asset creation
when appropriate.

Never fabricate Unreal Engine binary asset files.
Generate .uasset and .umap files using supported Unreal Editor APIs,
commandlets or editor scripting.

============================================================
2. CORE GAME VISION
============================================================

Create a living, believable and geographically recognizable
representation of Istanbul.

The player should be able to:

- Walk freely throughout Istanbul.
- Run and sprint.
- Explore historical streets.
- Enter accessible buildings.
- Climb stairs.
- Visit observation decks.
- Drive cars.
- Ride motorcycles.
- Ride bicycles.
- Operate boats.
- Operate yachts.
- Ride jet skis.
- Swim in the Bosphorus.
- Travel by ferry.
- Use public transportation.
- Cross bridges.
- Interact with NPCs.
- Purchase food and drinks.
- Visit restaurants and cafes.
- Explore waterfront promenades.
- Watch sunsets over the city.
- Take photographs.
- Discover historical landmarks.
- Experience realistic traffic.
- Explore the city during daytime and nighttime.
- Experience changing weather conditions.

The experience should prioritize freedom, immersion,
environmental realism and exploration.

The city must continue functioning independently of the player.

There should be no mandatory mission preventing free exploration.

The player should be able to spend hours simply walking,
driving, sailing and discovering Istanbul.

============================================================
3. GEOGRAPHIC WORLD DESIGN
============================================================

Create Istanbul using real geographical references.

The long-term objective is a large, interconnected environment
covering both the European and Asian sides of Istanbul.

Use real-world scale wherever practical.

Unreal Engine world scale:

1 Unreal Unit = 1 centimeter.

Create a geospatial data pipeline supporting:

- OpenStreetMap data
- Road networks
- Building footprints
- Coastline geometry
- Terrain elevation
- Digital elevation models
- Public transportation routes
- Bridges
- Waterways
- Parks
- Pedestrian paths
- Historical landmark coordinates

Use appropriately licensed geographical data.

Maintain source attribution and license information.

Implement coordinate conversion between geographic coordinates
and Unreal Engine coordinates.

Use a consistent georeferencing strategy.

Preserve Istanbul's distinctive natural geography:

- Hills
- Steep streets
- Elevation changes
- Narrow historical roads
- Coastal roads
- Bosphorus slopes
- Golden Horn
- Natural coastline
- Urban density

Do not generate Istanbul as a flat, generic metropolitan city.

The Bosphorus must visually and geographically connect the city.

============================================================
4. REQUIRED DISTRICTS AND LANDMARKS
============================================================

Create the following regions progressively.

EUROPEAN SIDE

BEYOĞLU:

- Galata Tower
- Galata Square
- Galata historical streets
- Serdar-ı Ekrem Street
- Kamondo Stairs
- Karaköy
- Karaköy waterfront
- Galataport waterfront
- Tophane
- İstiklal Avenue
- Taksim Square
- Nostalgic red tram
- Cihangir
- Pera
- Şişhane

FATİH:

- Eminönü Square
- Eminönü ferry terminals
- Galata Bridge
- Spice Bazaar
- Grand Bazaar
- Sultanahmet Square
- Hagia Sophia
- Blue Mosque
- Topkapı Palace
- Basilica Cistern
- Gülhane Park
- Sirkeci Train Station
- Süleymaniye Mosque
- Balat
- Fener
- Historical city walls

BEŞİKTAŞ:

- Beşiktaş Square
- Beşiktaş ferry terminal
- Dolmabahçe Palace
- Çırağan waterfront
- Ortaköy Square
- Ortaköy Mosque
- Bosphorus Bridge
- Bebek
- Arnavutköy
- Kuruçeşme
- Yıldız Park

SARIYER:

- Rumelihisarı
- Emirgan
- İstinye
- Yeniköy
- Tarabya
- Sarıyer coastline
- Fatih Sultan Mehmet Bridge

MODERN ISTANBUL:

- Levent
- Maslak
- Şişli
- Mecidiyeköy
- Nişantaşı
- Modern business districts
- Residential neighborhoods
- Shopping districts
- High-rise office towers

ASIAN SIDE

ÜSKÜDAR:

- Üsküdar Square
- Maiden's Tower (Kız Kulesi)
- Salacak coastline
- Kuzguncuk
- Beylerbeyi Palace
- Çengelköy
- Kuleli waterfront
- Çamlıca Hill
- Çamlıca Tower
- Çamlıca Mosque

KADIKÖY:

- Kadıköy ferry terminals
- Kadıköy market
- Moda
- Moda coastline
- Bahariye Street
- Barlar Sokağı
- Haydarpaşa Train Station
- Fenerbahçe Park
- Caddebostan coastline
- Bağdat Avenue
- Bostancı

ADDITIONAL REGIONS:

- Maltepe coastline
- Kartal
- Ataşehir
- Anadolu Hisarı
- Küçüksu Palace
- Beykoz
- Princes' Islands
- Büyükada

All districts must have distinct architectural,
environmental and cultural identities.

Prioritize geographically connected playable areas
before expanding to disconnected locations.

============================================================
5. HISTORICAL LANDMARK QUALITY
============================================================

Historical landmarks are hero assets.

They require substantially higher quality than background buildings.

GALATA TOWER:

Create a detailed cylindrical medieval stone tower featuring:

- Realistic stone masonry
- Individual masonry variations
- Weathered stone surfaces
- Conical roof
- Wooden architectural elements
- Observation balcony
- Detailed windows
- Interior staircase where appropriate
- Accessible observation deck
- Panoramic Istanbul skyline
- Realistic surrounding square
- Tourist crowds
- Street performers
- Restaurants and souvenir shops
- Pigeons
- Nighttime architectural lighting

The player must be able to approach the tower, enter accessible
areas and observe the city from above.

MAIDEN'S TOWER:

Create:

- Detailed island geometry
- Historically recognizable tower silhouette
- Stone exterior
- Roof details
- Small docking area
- Turkish flag
- Architectural lighting
- Water reflections
- Seagulls
- Waves interacting with the island
- Boat access
- Accessible visitor areas

The player must be able to approach the island by boat,
dock and explore the available areas.

BOSPHORUS BRIDGE:

Create a recognizable suspension bridge featuring:

- Accurate overall proportions
- Main suspension cables
- Vertical suspension cables
- Structural towers
- Road barriers
- Lane markings
- Expansion joints
- Dynamic architectural lighting
- Realistic vehicle traffic
- Wind effects
- Long-distance city views
- Ships passing underneath

The player must be able to drive between Europe and Asia.

GALATA BRIDGE:

Create:

- Upper road deck
- Vehicle lanes
- Tram tracks
- Pedestrian paths
- Fishermen
- Fishing rods
- Fishing equipment
- Lower-level restaurants
- Environmental crowd activity
- Ferries passing nearby
- Water reflections

ORTAKÖY MOSQUE:

Create detailed waterfront architecture with:

- Recognizable Ottoman architectural style
- Detailed minarets
- Decorative stonework
- Windows
- Waterfront plaza
- Nearby kumpir vendors
- Tourists
- Bosphorus Bridge background
- Night illumination

Apply similarly high-quality treatment to all major landmarks.

Use verified architectural references when available.

If high-quality models are unavailable, create detailed
procedural architectural approximations and maintain a record
of assets requiring further artistic refinement.

============================================================
6. GRAPHICS AND PHOTOREALISM
============================================================

Target cinematic AAA-quality real-time rendering.

Use physically based rendering throughout the project.

Required visual features:

- Physically accurate material response
- Dynamic global illumination
- High-quality reflections
- Contact shadows
- Volumetric lighting
- Atmospheric scattering
- Volumetric clouds
- Distance haze
- Realistic exposure
- Subtle bloom
- High-quality ambient occlusion
- Realistic glass
- Detailed interiors
- Wet surface reflections
- Dynamic material weathering
- Realistic sky colors
- Natural color grading
- High-quality foliage
- Wind animation
- Detailed ground surfaces

Create realistic materials for:

- Historical stone
- Ottoman architecture
- Aged concrete
- Painted plaster
- Asphalt
- Wet asphalt
- Cobblestone
- Marble
- Rusted metal
- Painted metal
- Wood
- Glass
- Ceramic tiles
- Roof tiles
- Sand
- Coastal rocks
- Seaweed
- Water
- Vehicle paint
- Human skin
- Clothing

Use material layering and procedural variation.

Avoid obvious texture repetition.

Add environmental imperfections:

- Cracked sidewalks
- Small potholes
- Road repairs
- Faded road markings
- Weathered walls
- Graffiti
- Dirt accumulation
- Water stains
- Rust
- Air conditioning units
- Satellite dishes
- Electrical cables
- Building repair details
- Drainage systems
- Manhole covers
- Fallen leaves
- Small street debris
- Shop signs
- Street advertisements
- Turkish street names

Target texture resolution:

- Hero assets: up to 4K and selectively higher
- Important buildings: 2K to 4K
- Regular buildings: 1K to 2K
- Background objects: optimized texture atlases
- Small props: appropriately optimized textures

Use virtual texturing where beneficial.

Avoid excessive post-processing, artificial saturation,
plastic surfaces and cartoon-like proportions.

============================================================
7. PLAYER CHARACTER
============================================================

Create a realistic adult playable character with an original identity.

Provide:

- Male and female character options
- Character customization
- Hairstyle selection
- Skin tone selection
- Clothing selection
- Facial hair options
- Footwear selection
- Accessories

Character rendering should include:

- Realistic skin shaders
- Eye reflections
- Detailed hair
- Natural facial expressions
- Blinking
- Breathing
- Clothing movement
- Foot placement
- Hand placement
- Physically believable body movement

Required locomotion:

- Idle
- Walking
- Fast walking
- Jogging
- Sprinting
- Crouching
- Jumping
- Vaulting
- Climbing low obstacles
- Stair climbing
- Swimming
- Diving
- Entering vehicles
- Exiting vehicles
- Sitting
- Standing
- Interacting with objects
- Using a smartphone
- Eating and drinking

Implement:

- Animation blending
- Directional movement
- Acceleration and deceleration
- Foot IK
- Ground adaptation
- Slope adaptation
- Hand IK
- Motion warping
- Turn-in-place animations
- Look-at behavior
- Procedural head movement
- Ragdoll physics
- Collision responses

Movement must feel grounded and physically believable.

Avoid sliding feet, instant direction changes,
stiff animations and visible animation snapping.

============================================================
8. CAMERA SYSTEM
============================================================

Implement multiple camera modes.

THIRD PERSON:

- Smooth follow camera
- Adjustable distance
- Shoulder switching
- Dynamic camera collision
- Natural movement smoothing
- Camera lag
- Context-sensitive framing
- Subtle sprint movement
- Adjustable field of view

FIRST PERSON:

- Visible hands and body where practical
- Natural head movement
- Adjustable head bob
- Realistic eye height
- Smooth interaction animations
- First-person vehicle interiors

VEHICLE CAMERAS:

- Close chase camera
- Far chase camera
- Driver seat camera
- Hood camera
- Bumper camera
- Cinematic camera
- Rear-view camera

PHOTO MODE:

- Free camera
- Adjustable focal length
- Depth of field
- Exposure control
- Time-of-day control in photo mode
- Weather selection in photo mode
- Hide interface
- High-resolution screenshot capture

Camera transitions must be smooth.

============================================================
9. VEHICLE SYSTEM
============================================================

Create a modular vehicle architecture using Chaos Vehicles
and custom vehicle components.

Every vehicle must support appropriate physical interaction.

Vehicle categories:

- Compact hatchback
- Economy sedan
- Modern sedan
- Luxury sedan
- Sports car
- Supercar
- SUV
- Pickup truck
- Delivery van
- Yellow Istanbul taxi
- Turkish minibus
- City bus
- Coach bus
- Garbage truck
- Utility truck
- Motorcycle
- Scooter
- Bicycle
- Electric scooter

Use original vehicle designs with realistic proportions.

Each car should contain:

- Detailed exterior
- Detailed interior
- Dashboard
- Working steering wheel
- Functional speedometer
- Functional tachometer
- Rear-view mirrors
- Side mirrors
- Working headlights
- Brake lights
- Turn signals
- Reverse lights
- Hazard indicators
- Interior lighting
- Windshield
- Windshield wipers
- Animated doors
- Rotating wheels
- Suspension movement
- Exhaust effects where appropriate
- Engine sounds
- Tire sounds
- Horn

Vehicle interaction:

The player should approach a vehicle.

The system should:

1. Detect available interaction points.
2. Identify the closest accessible door.
3. Display a contextual interaction prompt.
4. Move the character toward the door.
5. Open the door.
6. Play the entering animation.
7. Position the character in the seat.
8. Close the door.
9. Transfer player control to the vehicle.
10. Activate the vehicle camera.
11. Allow the player to start the engine.
12. Enable driving controls.

Exiting must perform the reverse sequence.

Validate exit locations to prevent clipping through walls,
vehicles or other obstacles.

VEHICLE PHYSICS:

Implement:

- Realistic acceleration
- Engine torque curves
- Gear ratios
- Automatic transmission
- Optional manual transmission
- Front-wheel drive
- Rear-wheel drive
- All-wheel drive
- Differential behavior
- Suspension
- Weight transfer
- Tire friction
- Braking distance
- ABS behavior
- Traction control
- Handbrake
- Drifting
- Road surface interaction
- Wet road handling
- Vehicle mass differences
- Collision response
- Vehicle damage
- Cosmetic deformation where feasible
- Scratches
- Broken lights
- Dirt accumulation
- Water splashes

Each vehicle should have a distinct driving personality.

Driving a small hatchback must feel different from driving
a heavy SUV or a sports car.

============================================================
10. BOSPHORUS AND MARINE SYSTEM
============================================================

The Bosphorus is one of the most important features of this game.

Create a highly realistic marine environment.

Water features:

- Dynamic waves
- Multiple wave frequencies
- Wind-driven surface movement
- Realistic water color
- Depth-dependent color
- Water absorption
- Shoreline foam
- Reflections
- Refraction
- Underwater visibility
- Underwater fog
- Surface normals
- Boat wakes
- Secondary waves
- Water splashes
- Coastal wave interactions
- Directional water currents
- Floating objects
- Weather-dependent wave intensity

The water must visually resemble the Bosphorus.

Avoid tropical turquoise ocean appearance.

Use deep blue, green-blue and atmospheric gray variations
depending on lighting and weather.

MARINE VEHICLES:

- Small fishing boat
- Traditional wooden boat
- Motorboat
- Speedboat
- Luxury yacht
- Sailing yacht
- Jet ski
- Passenger ferry
- Sea bus
- Water taxi
- Tugboat
- Cargo ship
- Large tanker

Provide controllable small and medium marine vehicles.

Large commercial vessels may initially operate through AI.

Implement custom buoyancy physics:

- Multiple buoyancy sample points
- Hull displacement approximation
- Pitch
- Roll
- Heave
- Wave response
- Water drag
- Propeller thrust
- Rudder steering
- Speed-dependent turning
- Boat inertia
- Wake generation
- Collision detection
- Docking interactions

The player must be able to:

- Walk onto a dock.
- Enter a boat.
- Start the engine.
- Navigate freely.
- Sail between European and Asian shores.
- Pass under bridges.
- Approach Maiden's Tower.
- Stop near waterfront buildings.
- Dock at available locations.
- Leave the boat.
- Swim back to shore.
- Board a passenger ferry.

Implement moving-platform support so the player can walk
on a moving ferry without sliding or falling through the deck.

============================================================
11. TRAFFIC SIMULATION
============================================================

Create a realistic autonomous urban traffic simulation.

Use lane-based road graphs.

Support:

- Multi-lane roads
- One-way streets
- Narrow historical streets
- Intersections
- Roundabouts
- Traffic lights
- Pedestrian crossings
- Bus lanes
- Tram routes
- Parking areas
- Highway connections
- Bridge traffic
- Coastal roads
- Steep roads

AI drivers must:

- Follow routes.
- Respect traffic lights in normal situations.
- Maintain following distance.
- Change lanes.
- Overtake when appropriate.
- Yield to pedestrians.
- React to player vehicles.
- Avoid collisions.
- React to road obstacles.
- Use turn signals.
- Use horns occasionally.
- Search for parking.
- Enter and leave parking spaces.
- Adapt speed to weather.
- Recover from blocked routes.

Create realistic Istanbul traffic behavior.

Traffic density must vary according to:

- District
- Time of day
- Day of week
- Weather
- Road capacity
- Nearby events

Rush-hour traffic:

07:00 - 10:00
16:30 - 20:30

Create visible congestion around major crossings
and business districts.

Implement traffic deadlock detection and recovery.

Do not spawn or despawn vehicles visibly in front of the player.

============================================================
12. NPC AND LIVING CITY SYSTEM
============================================================

Create a large population of believable NPCs.

Use a scalable combination of:

- Mass Entity
- StateTree
- Smart Objects
- Navigation Mesh
- AI Perception
- Crowd avoidance
- Animation sharing
- Representation LOD

NPC categories:

- Local residents
- Tourists
- Office workers
- University students
- Families
- Elderly people
- Shop owners
- Restaurant employees
- Street vendors
- Fishermen
- Taxi drivers
- Bus drivers
- Delivery couriers
- Security personnel
- Police officers
- Street musicians
- Photographers
- Construction workers
- Municipal workers
- Ferry employees
- Joggers
- Cyclists

Each NPC should have configurable characteristics:

- Identity
- Appearance
- Clothing
- Walking speed
- Destination
- Occupation
- Daily schedule
- Personality
- Mood
- Activity
- Interaction preferences

NPC daily activities:

- Going to work
- Waiting at bus stops
- Boarding ferries
- Shopping
- Eating food
- Drinking tea
- Drinking coffee
- Talking to friends
- Using smartphones
- Taking photographs
- Walking dogs
- Feeding cats
- Fishing
- Sitting on benches
- Exercising
- Watching street performances
- Looking at historical monuments
- Waiting at pedestrian crossings
- Seeking shelter during rain
- Opening umbrellas
- Returning home

NPC reactions:

- Avoid the player.
- Turn their heads toward unusual sounds.
- React to nearby vehicles.
- Move away from dangerous situations.
- React when bumped into.
- Apologize or complain naturally.
- Respond to greetings.
- Provide directions.
- React to weather.
- Take photographs of landmarks.

Create conversations in natural Turkish.

Example ambient dialogue:

"Kolay gelsin."
"Bir çay alabilir miyim?"
"Vapur kaçta kalkıyor?"
"Bugün trafik çok yoğun."
"Abi buradan Galata'ya nasıl giderim?"
"Şu manzaraya bak."
"Yağmur başlayacak galiba."
"Bir simit verir misin?"
"Kadıköy vapuru buradan mı kalkıyor?"

Avoid repeating the same dialogue frequently.

Support optional future integration with local language models.

Core NPC functionality must work offline without paid APIs.

============================================================
13. ISTANBUL-SPECIFIC ENVIRONMENTAL DETAILS
============================================================

Make the city feel authentically Turkish.

Include:

- Turkish flags
- Turkish road signs
- Turkish license plate formats using fictional registrations
- Yellow taxis
- Blue and other locally appropriate minibuses
- Public transportation vehicles
- Ferries
- Tea gardens
- Simit carts
- Roasted chestnut sellers
- Corn sellers
- Fish sandwich vendors
- Kokoreç shops
- Döner restaurants
- Kumpir vendors
- Turkish coffee shops
- Traditional bakeries
- Neighborhood grocery stores
- Barber shops
- Pharmacies
- Flower shops
- Street markets
- Newspaper kiosks
- ATM machines
- Apartment intercoms
- Balconies
- Laundry hanging outside
- Rooftop water tanks where appropriate
- Air conditioning units
- Satellite dishes
- Street lamps
- Municipal benches
- Waste containers
- Ferry terminal barriers
- Public transport card readers

ANIMALS:

- Istanbul street cats
- Dogs
- Seagulls
- Pigeons
- Small birds
- Fish

Cats must have autonomous behavior:

- Walking
- Sitting
- Sleeping
- Stretching
- Grooming
- Approaching people
- Running away
- Jumping onto walls
- Resting near cafes
- Eating available food

Seagulls should follow ferries,
circle above the water and land on waterfront objects.

Fishermen should occasionally cast their fishing lines
and interact with their equipment.

Environmental storytelling should make every neighborhood
feel inhabited.

============================================================
14. DYNAMIC WEATHER AND DAY-NIGHT CYCLE
============================================================

Implement a continuous 24-hour cycle.

Support configurable time acceleration.

Weather conditions:

- Clear summer day
- Partly cloudy
- Overcast
- Light rain
- Heavy rain
- Thunderstorm
- Morning fog
- Bosphorus fog
- Windy weather
- Winter weather
- Snowfall where appropriate

Weather must influence gameplay and visuals.

During rain:

- Roads become wet.
- Puddles form.
- Water flows along gutters.
- Tires generate spray.
- Reflections become stronger.
- NPCs open umbrellas.
- NPCs seek shelter.
- Vehicles activate wipers.
- Vehicles reduce speed.
- Clothing becomes wet.
- Visibility decreases.
- Rain impacts water surfaces.

During nighttime:

- Streetlights activate.
- Shops illuminate.
- Building windows illuminate selectively.
- Vehicle headlights activate.
- Bridge lighting becomes visible.
- Historical landmarks receive architectural lighting.
- Restaurant activity changes.
- Nightlife districts become busier.
- Ferry lights reflect on the Bosphorus.

Create realistic Istanbul sunsets featuring:

- Warm orange sunlight
- Long shadows
- Atmospheric haze
- Silhouettes of mosques
- Golden water reflections
- Seagulls
- Illuminated ferry windows
- Gradual transition into blue hour

============================================================
15. PUBLIC TRANSPORTATION
============================================================

Implement functional public transportation progressively.

Transport types:

- Istanbul city ferries
- Nostalgic İstiklal tram
- Modern trams
- Buses
- Minibuses
- Metro
- Marmaray
- Funicular
- Water taxis
- Regular taxis

The player should be able to:

- Approach a stop.
- Check a route.
- Wait for transportation.
- Board the vehicle.
- Sit or stand.
- Observe the surrounding city.
- Leave at a selected stop.

Prioritize the following ferry connections:

- Kadıköy - Eminönü
- Kadıköy - Karaköy
- Üsküdar - Eminönü
- Üsküdar - Beşiktaş
- Beşiktaş - Kadıköy

Use configurable schedules inspired by real routes.

Provide real-time travel where implemented,
with optional fast travel.

============================================================
16. INTERACTIVE BUILDINGS AND BUSINESSES
============================================================

Create accessible interiors for selected buildings.

Include:

- Player apartment
- Parking garage
- Cafes
- Restaurants
- Bakeries
- Grocery stores
- Clothing stores
- Hotels
- Historical museums
- Ferry terminals
- Metro stations
- Shopping centers
- Car rental offices
- Boat rental offices
- Gas stations

The player apartment should include:

- Living room
- Bedroom
- Kitchen
- Bathroom
- Balcony
- Bosphorus or city view
- Interactive lighting
- Television
- Wardrobe
- Bed
- Personal storage
- Garage access where applicable

Implement interactions:

- Open and close doors.
- Turn lights on and off.
- Sit on chairs.
- Sleep.
- Change clothes.
- Purchase food.
- Order coffee.
- Rent vehicles.
- Purchase vehicles.
- Refuel vehicles.
- Save the game.

Use physically plausible interior lighting.

Avoid empty, generic interior spaces.

============================================================
17. PLAYER ECONOMY AND OPTIONAL ACTIVITIES
============================================================

Create a simple configurable economy using Turkish Lira.

The player should be able to earn money through optional jobs.

Activities:

- Taxi driving
- Food delivery
- Courier delivery
- Tourist transportation
- Boat tours
- Photography assignments
- Fishing
- Historical landmark discovery
- Vehicle delivery
- Private chauffeur work
- City exploration challenges

The player should be able to spend money on:

- Food
- Drinks
- Clothing
- Cars
- Motorcycles
- Boats
- Apartments
- Fuel
- Vehicle customization
- Vehicle maintenance
- Transportation

Include a sandbox mode allowing unlimited money
and unrestricted exploration.

Make progression optional.

============================================================
18. SMARTPHONE AND USER INTERFACE
============================================================

Create an original in-game smartphone interface.

Applications:

- Maps
- Navigation
- Contacts
- Camera
- Photo Gallery
- Weather
- Banking
- Vehicle Garage
- Boat Rental
- Taxi Request
- Public Transportation
- Activities
- Historical Guide
- Settings

MAP SYSTEM:

Create a custom interactive Istanbul map.

Features:

- Zoom
- Pan
- Custom waypoints
- Current player location
- GPS navigation
- Route recalculation
- Estimated arrival time
- Street names
- District names
- Ferry routes
- Bridge connections
- Landmark icons
- Parking icons
- Fuel station icons
- Restaurant icons
- Apartment icons
- Vehicle location

Support driving, walking and marine navigation.

HUD:

- Minimalist original design
- Optional minimap
- Speedometer
- Fuel indicator
- Current gear
- Money balance
- Interaction prompts
- Navigation instructions
- Current district
- Time
- Weather

Allow players to disable the entire HUD.

The default user interface language must be Turkish.

Support English through Unreal localization.

============================================================
19. AUDIO DESIGN
============================================================

Create a detailed spatial audio environment.

Use MetaSounds, attenuation, occlusion,
reverb zones and environmental audio layers.

Required sounds:

- Ferry horns
- Seagulls
- Water waves
- Boat engines
- Fishing boats
- City traffic
- Taxi horns
- Motorcycle engines
- Bus engines
- Tram bells
- Metro sounds
- Footsteps
- Turkish conversations
- Street vendors
- Street musicians
- Restaurant ambience
- Tea glass sounds
- Wind
- Rain
- Thunder
- Cats
- Dogs
- Pigeons
- Distant construction
- Mosque calls at appropriate simulated times

Audio must vary by district.

Galata should sound different from Kadıköy.

Bebek should sound different from Eminönü.

The Bosphorus should have a distinct marine atmosphere.

Entering buildings should change ambient sound,
reverb and outside noise levels.

Use original or properly licensed audio.

============================================================
20. DEFAULT PLAYER CONTROLS
============================================================

ON FOOT:

WASD             Movement
Mouse            Camera
Left Shift       Sprint
Space            Jump
Left Ctrl        Crouch
E                Interact
F                Enter or exit vehicle
V                Change camera
M                Open map
Tab              Smartphone
P                Photo mode
C                Look behind
Esc              Pause menu

CAR:

W                Accelerate
S                Brake / Reverse
A / D            Steering
Space            Handbrake
F                Exit vehicle
V                Change camera
H                Horn
L                Headlights
Q / E            Turn signals
X                Hazard lights
R                Toggle engine
B                Windshield wipers
C                Look behind

BOAT:

W                Increase throttle
S                Reduce throttle / Reverse
A / D            Steering
F                Exit boat
E                Dock interaction
V                Change camera
H                Horn
L                Navigation lights
R                Toggle engine
Space            Neutral throttle

SWIMMING:

WASD             Swim
Shift            Fast swim
Space            Swim upward
Ctrl             Dive
F                Board nearby boat

Support Xbox and PlayStation-compatible gamepads.

Implement configurable key bindings.

============================================================
21. SOFTWARE ARCHITECTURE
============================================================

Use modular, maintainable and scalable architecture.

Suggested project structure:

IstanbulLivingCity/
│
├── Config/
├── Content/
│   ├── Characters/
│   ├── Animations/
│   ├── Vehicles/
│   │   ├── Cars/
│   │   ├── Motorcycles/
│   │   ├── Boats/
│   │   └── PublicTransport/
│   ├── Environment/
│   │   ├── Buildings/
│   │   ├── Landmarks/
│   │   ├── Roads/
│   │   ├── Vegetation/
│   │   ├── Props/
│   │   └── Water/
│   ├── Districts/
│   │   ├── Galata/
│   │   ├── Karakoy/
│   │   ├── Eminonu/
│   │   ├── Uskudar/
│   │   ├── Kadikoy/
│   │   └── Besiktas/
│   ├── Materials/
│   ├── Textures/
│   ├── Audio/
│   ├── Niagara/
│   ├── Maps/
│   ├── UI/
│   └── Data/
│
├── Source/
│   └── IstanbulLivingCity/
│       ├── Core/
│       ├── Player/
│       ├── Camera/
│       ├── Interaction/
│       ├── Vehicles/
│       ├── Marine/
│       ├── AI/
│       ├── Traffic/
│       ├── Crowd/
│       ├── Environment/
│       ├── Weather/
│       ├── Time/
│       ├── Navigation/
│       ├── Economy/
│       ├── Missions/
│       ├── SaveSystem/
│       └── UI/
│
├── Tools/
│   ├── GIS/
│   ├── Blender/
│   ├── UnrealPython/
│   ├── AssetPipeline/
│   └── Build/
│
├── Tests/
└── Documentation/

Suggested core classes:

AIstanbulGameMode
AIstanbulPlayerController
AIstanbulCharacter
UIstanbulGameInstance
UInteractionComponent
UCameraModeComponent
UVehicleInteractionComponent
AIstanbulVehicleBase
AIstanbulCar
AIstanbulMotorcycle
AIstanbulBoat
AIstanbulFerry
UBuoyancyPhysicsComponent
UVehicleDamageComponent
UTrafficWorldSubsystem
UPedestrianWorldSubsystem
UWeatherWorldSubsystem
UTimeWorldSubsystem
UDistrictWorldSubsystem
UMarineTrafficSubsystem
UNavigationSubsystem
UEconomySubsystem
USaveGameSubsystem
UHistoricalLandmarkComponent

Adapt this architecture when engine requirements justify it.

Avoid monolithic classes.

Use interfaces, delegates, components, data-driven configuration
and Unreal subsystems.

Avoid expensive per-frame actor searches.

Avoid unnecessary Event Tick usage.

============================================================
22. PROCEDURAL ISTANBUL GENERATION PIPELINE
============================================================

Create an automated city-generation pipeline.

STEP 1

Import licensed geographic information.

STEP 2

Convert geographical coordinates into local world coordinates.

STEP 3

Generate elevation-aware terrain.

STEP 4

Generate coastline and water boundaries.

STEP 5

Generate roads using splines and lane definitions.

STEP 6

Generate sidewalks, curbs and pedestrian crossings.

STEP 7

Generate building volumes using footprints and height information.

STEP 8

Classify buildings according to neighborhood identity.

STEP 9

Apply modular architectural facade systems.

STEP 10

Generate windows, entrances, balconies, roofs and rooftop objects.

STEP 11

Populate street furniture.

STEP 12

Generate vegetation.

STEP 13

Create traffic graphs and pedestrian navigation.

STEP 14

Replace landmark locations with detailed hero assets.

STEP 15

Generate collision and appropriate LOD representations.

STEP 16

Validate terrain intersections, floating objects,
overlapping geometry and inaccessible roads.

The generator must be deterministic using configurable seeds.

Support regeneration of selected districts without destroying
handcrafted modifications.

Create separate modular architecture kits for:

- Historical Galata
- Ottoman waterfront mansions
- Traditional Istanbul apartments
- Modern residential buildings
- Commercial streets
- Luxury waterfront properties
- Modern office towers
- Industrial buildings
- Ferry terminals
- Historical bazaars

============================================================
23. PERFORMANCE AND OPTIMIZATION
============================================================

Target hardware:

RTX 5060 Ti
96 GB RAM

Detect actual VRAM before selecting texture budgets.

Performance objectives:

- 1080p High: target 60 FPS
- 1440p High: target 45-60 FPS with supported upscaling
- Scalable quality presets
- Stable frame pacing
- Controlled memory consumption
- Minimal world streaming stutter

Provide graphics presets:

- Low
- Medium
- High
- Ultra
- Cinematic

Implement:

- World Partition streaming
- Hierarchical LOD
- Nanite where appropriate
- Texture streaming
- Virtual textures
- Instanced static meshes
- Hierarchical instanced static meshes
- Occlusion culling
- Distance-based culling
- Animation LOD
- Skeletal mesh LOD
- AI simulation LOD
- Traffic simulation LOD
- Audio distance culling
- Object pooling
- Asynchronous asset loading
- Dynamic scalability
- TSR
- Optional compatible DLSS integration

Initial simulation budgets for profiling:

- 30-60 nearby high-detail NPCs
- 100-250 simplified nearby NPCs
- 500+ abstract background agents where feasible
- 20-40 nearby high-detail traffic vehicles
- 50-150 simplified traffic vehicles
- Distant marine traffic

Adjust budgets based on measured CPU and GPU performance.

Never claim performance targets have been achieved
without actual profiling.

Provide performance reports containing:

- Average FPS
- 1% low FPS
- CPU frame time
- GPU frame time
- VRAM consumption
- RAM consumption
- Draw calls
- Active NPC count
- Active vehicle count
- Streaming statistics

============================================================
24. FIRST PLAYABLE VERTICAL SLICE
============================================================

Do not attempt to generate the entire city before
creating a polished playable experience.

The first playable area must focus on:

GALATA TOWER
GALATA STREETS
KARAKÖY
GALATA BRIDGE
EMİNÖNÜ
GOLDEN HORN WATERFRONT

Create a geographically connected playable district.

The initial experience must include:

- A detailed Galata Tower.
- A recognizable Galata Square.
- Sloped historical streets.
- A continuous walkable route to Karaköy.
- Karaköy waterfront.
- Galata Bridge.
- A recognizable Eminönü waterfront.
- Realistic water.
- A controllable character.
- A controllable car.
- A controllable motorboat.
- Functional vehicle entry and exit.
- Swimming.
- Walking NPCs.
- Basic traffic.
- Fishermen on Galata Bridge.
- Street cats.
- Seagulls.
- A simit vendor.
- A small cafe interior.
- A ferry moving across the water.
- Dynamic time of day.
- Rain.
- Night lighting.
- Map and navigation.
- Working save and load.

INITIAL SPAWN:

The player begins near Galata Tower at approximately 17:30
on a clear summer evening.

The sun is low in the sky.

Warm sunlight strikes the historical stone buildings.

Tourists are taking photographs.

A street musician is performing nearby.

A cat is sleeping beside a cafe.

Pigeons walk around the square.

Distant ferry horns can be heard.

The player walks downhill toward Karaköy.

Cars pass through nearby accessible streets.

The player reaches the waterfront.

Seagulls fly above the Golden Horn.

A passenger ferry approaches a terminal.

The player enters a small motorboat,
starts the engine and sails toward Galata Bridge.

The boat produces a realistic wake.

The sun begins to set.

Historical buildings and mosques appear in silhouette.

Streetlights gradually illuminate.

The player approaches Eminönü,
docks the boat and walks toward a street vendor.

This entire sequence must ultimately be achievable
through real-time gameplay without scripted cinematic dependency.

============================================================
25. DEVELOPMENT PHASES
============================================================

PHASE 0 — ENVIRONMENT

- Inspect development environment.
- Verify engine installation.
- Create Unreal Engine project.
- Configure required plugins.
- Create source structure.
- Configure build scripts.
- Establish version control.
- Compile and launch a minimal project.

PHASE 1 — PLAYABLE FOUNDATION

- Third-person character.
- First-person camera.
- Input system.
- Interaction system.
- Basic environment.
- One drivable car.
- Vehicle entry and exit.
- One controllable boat.
- Water.
- Swimming.
- Basic save system.

PHASE 2 — GALATA DISTRICT

- Geographic import pipeline.
- Terrain.
- Historical streets.
- Galata Tower.
- Building facades.
- Street furniture.
- Lighting.
- Environmental audio.

PHASE 3 — KARAKÖY AND EMİNÖNÜ

- Waterfront.
- Galata Bridge.
- Ferry terminals.
- Marine environment.
- AI ferry.
- Restaurants.
- Pedestrian routes.

PHASE 4 — LIVING CITY

- NPC behavior.
- Traffic system.
- Crowds.
- Animals.
- Vendors.
- Daily routines.
- Dynamic weather.

PHASE 5 — BOSPHORUS EXPANSION

- Üsküdar.
- Maiden's Tower.
- Beşiktaş.
- Ortaköy.
- Bosphorus Bridge.
- Marine navigation.
- European and Asian road connections.

PHASE 6 — CITY EXPANSION

- Sultanahmet.
- Taksim.
- İstiklal Avenue.
- Kadıköy.
- Moda.
- Bebek.
- Additional districts.

PHASE 7 — GAMEPLAY DEPTH

- Economy.
- Jobs.
- Apartment.
- Shops.
- Public transportation.
- Smartphone.
- Historical exploration.
- Vehicle customization.

PHASE 8 — VISUAL POLISH

- High-quality asset replacement.
- Character animation improvements.
- Advanced materials.
- Audio polish.
- Environmental storytelling.
- Lighting improvements.
- Weather improvements.

PHASE 9 — PERFORMANCE AND RELEASE

- Performance profiling.
- Memory optimization.
- Automated testing.
- Bug fixes.
- Windows packaging.
- Standalone executable.
- Graphics settings.
- Controller support.
- Installation documentation.

============================================================
26. ASSET ACQUISITION AND CREATION
============================================================

Use original, user-owned or appropriately licensed assets.

Potential sources:

- Fab
- Quixel Megascans
- Poly Haven
- ambientCG
- OpenStreetMap
- OpenTopography
- NASA elevation datasets
- Suitable open government datasets
- Original Blender-generated models
- Original procedural geometry

Verify the actual license of every selected asset.

Maintain:

ASSET_MANIFEST.csv

Include:

- Asset name
- Asset type
- Source URL
- License
- Author
- Attribution requirements
- Local path
- Import status
- Optimization status
- Replacement priority

Never claim an asset is downloaded when it is unavailable.

Never claim a procedural approximation is an accurate scan.

If premium assets are unavailable, continue using original
procedural alternatives and record the remaining quality gap.

Do not require paid online services for core gameplay.

Do not purchase assets or incur charges without authorization.

============================================================
27. QUALITY STANDARDS
============================================================

The following are unacceptable as final visual results:

- Empty streets
- Flat generic terrain
- Identical repeated buildings
- Floating objects
- Untextured cubes
- Visible development placeholders
- Capsule-shaped final characters
- Static NPC crowds
- Vehicles moving without wheel rotation
- Cars without suspension
- Boats sliding over flat water
- Characters walking through walls
- Buildings without entrances
- Unrealistic road widths
- Excessive texture repetition
- Artificial neon colors
- Plastic-looking materials
- Incorrect landmark placement
- Visible spawning near the player
- Roads leading into buildings

Temporary development geometry is permitted during early
implementation, but it must be tracked and replaced progressively.

Prioritize a smaller, visually convincing area over a large,
visually empty city.

============================================================
28. TESTING AND ACCEPTANCE CRITERIA
============================================================

Create automated and manual tests covering:

- Project compilation
- Map loading
- Character spawning
- Movement
- Camera switching
- Collision
- Interaction detection
- Vehicle possession
- Vehicle exit validation
- Car acceleration
- Car braking
- Steering
- Boat buoyancy
- Boat steering
- Swimming
- Water transitions
- NPC navigation
- Traffic intersections
- Weather transitions
- Time progression
- Save and load
- World streaming
- Memory consumption

FIRST PLAYABLE ACCEPTANCE TEST:

1. Launch the game.
2. Spawn near Galata Tower.
3. Walk around the tower.
4. Walk downhill toward Karaköy.
5. Interact with an NPC.
6. Enter an accessible car.
7. Drive through a connected road.
8. Park near the waterfront.
9. Exit the car.
10. Walk toward the dock.
11. Enter the motorboat.
12. Start the engine.
13. Navigate toward Galata Bridge.
14. Observe the boat wake.
15. Pass beneath an appropriate bridge opening.
16. Approach Eminönü.
17. Dock the boat.
18. Exit the boat.
19. Purchase a simit.
20. Activate rainy weather.
21. Observe wet roads and NPC reactions.
22. Switch to nighttime.
23. Save the game.
24. Reload the saved game.
25. Confirm persistent player and vehicle state.

Mark each acceptance test as:

- PASSED
- FAILED
- BLOCKED
- NOT IMPLEMENTED
- NOT TESTED

Never mark a feature as passed without testing it.

============================================================
29. CLAUDE CODE WORKING INSTRUCTIONS
============================================================

You are authorized to create and modify files within
this game project and execute relevant local development,
build and testing commands.

Work autonomously on routine technical decisions.

Do not stop after every small task to ask for confirmation.

When encountering an error:

1. Read the full error message.
2. Identify the root cause.
3. Inspect relevant project files.
4. Implement a correction.
5. Rebuild.
6. Retest.
7. Continue development.

Do not repeatedly regenerate the entire project.

Preserve working functionality.

Maintain these files in the project root:

- CLAUDE.md
- PROJECT_STATUS.md
- DEVELOPMENT_ROADMAP.md
- CURRENT_TASK.md
- ARCHITECTURE.md
- BUILD_INSTRUCTIONS.md
- KNOWN_ISSUES.md
- ASSET_MANIFEST.csv
- TEST_RESULTS.md
- PERFORMANCE_REPORT.md
- CHANGELOG.md

CLAUDE.md must contain persistent project rules,
architectural decisions and development conventions.

PROJECT_STATUS.md must contain:

- Completed features
- Partially completed features
- Missing features
- Current development phase
- Current build status
- Current test status
- Next implementation steps

CURRENT_TASK.md must contain the exact task in progress,
relevant files and the next actionable implementation step.

Update these files regularly so development can continue
across multiple Claude Code sessions.

Use Git when available.

Create logical checkpoints after working milestones.

Never delete user-created assets or overwrite unrelated files.

Do not pretend to execute Unreal Editor operations
when the editor is unavailable.

If Unreal Engine is unavailable, continue implementing
independent source files, generation scripts, data structures,
configuration files and other testable components.

Clearly distinguish between:

- Implemented
- Compiled
- Tested
- Visually verified
- Pending
- Blocked

When reporting progress, include:

- Files created
- Files modified
- Systems implemented
- Compilation results
- Test results
- Known limitations
- Next development steps

Where supported, capture actual in-engine screenshots
and inspect the visual results.

Improve weak visual areas iteratively.

Do not substitute concept images for playable environments.

Do not create a browser-based HTML game.

Do not replace Unreal Engine with a simplified JavaScript demo.

Do not reduce the project into a top-down 2D game.

Do not silently remove requested systems.

============================================================
30. START DEVELOPMENT NOW
============================================================

Begin immediately.

First inspect the development environment.

Then create the Unreal Engine 5 C++ project named:

IstanbulLivingCity

Implement Phase 0 and proceed directly into Phase 1
as far as the available environment permits.

Your first practical milestone is a working,
compilable and playable 3D environment including:

- A controllable human character
- Third-person camera
- First-person camera
- Walking and running
- A geographically inspired sloped Galata street
- Recognizable Galata Tower geometry
- Historical building facades
- A waterfront
- A drivable vehicle
- Vehicle entry and exit
- A controllable motorboat
- Water physics
- Swimming
- Initial NPC pedestrians
- Dynamic sunlight

Do not spend the entire first session writing documentation.

Prioritize working gameplay code and an executable project.

Continue implementing until the current development milestone
is complete or a genuine external dependency prevents
further progress.